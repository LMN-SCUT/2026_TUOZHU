"""Host-run the actual receiver state machine with mocked clock/UART/OLED."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "Firmware/CloudLadder/Src/tilt_link.c").read_text()
source = "\n".join(line for line in source.splitlines() if not line.startswith("#include"))
for name in ("TiltLink_Init", "UART4_IRQHandler"):
    start = source.index("void " + name + "(")
    body = source.index("{", start)
    end, depth = body + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    source = source[:start] + source[end:]
prefix = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "tilt_protocol.h"
typedef struct { int dummy; } UART_HandleTypeDef;
UART_HandleTypeDef huart2;
static uint32_t clock_ms;
static bool visible;
static int16_t shown;
static char reply[128];
static unsigned transmissions;
static uint32_t HAL_GetTick(void) { return clock_ms; }
static uint32_t __get_PRIMASK(void) { return 0; }
static void __disable_irq(void) {}
static void __set_PRIMASK(uint32_t mask) { (void)mask; }
static void OledDisplay_SetTiltTenths(int16_t angle, bool valid) { shown=angle; visible=valid; }
static int HAL_UART_Transmit(UART_HandleTypeDef *u, uint8_t *b, uint16_t n, unsigned wait)
{
  (void)wait;
  if (u==&huart2) { memcpy(reply,b,n); reply[n]=0; }
  else transmissions++;
  return 0;
}
'''
suffix = r'''
static void inject(uint16_t seq, uint32_t token, uint8_t valid, uint16_t maximum, int corrupt)
{
  TiltMessage m={TILT_DATA,valid,seq,12,maximum,token};
  uint8_t bytes[16]; unsigned i;
  TiltEncode(bytes,&m);
  if(corrupt) bytes[14]^=1;
  for(i=0;i<16;i++) { rx[head]=bytes[i]; head=(head+1)&255; }
  TiltLink_Process();
}
int main(void)
{
  inject(1,0,1,187,0); assert(visible && shown==187);
  clock_ms=1000; inject(1,0,1,187,0); /* duplicate does not renew lease */
  clock_ms=1501; TiltLink_Process(); assert(!visible);
  inject(2,0,1,190,1); assert(!visible); /* bad CRC */
  inject(2,0,0,190,0); assert(!visible); /* invalid sensor */
  inject(3,0,1,190,0); assert(visible);
  assert(TiltLink_Reset(123)); TiltLink_Process(); assert(!visible && transmissions==1);
  clock_ms+=300; TiltLink_Process(); assert(transmissions==2);
  inject(4,0,1,190,0); assert(!visible && resetting); /* stale epoch */
  inject(5,123,1,15,0); assert(visible && shown==15 && !resetting);
  assert(strstr(reply,"ACK,TILT,RESET,123"));
  TiltLink_Reset(456); clock_ms+=5000; TiltLink_Process();
  assert(!visible && reset_failed && strstr(reply,"NACK,TILT,TIMEOUT,456"));
  inject(6,123,1,20,0); assert(!visible); /* old epoch after timeout */
  inject(7,456,1,21,0); assert(visible && !reset_failed); /* late acknowledgement */
  rx_error=true; TiltLink_Process(); assert(!visible);
  clock_ms=0xFFFFFF00U; inject(8,456,1,22,0); assert(visible);
  clock_ms=0x00000500U; TiltLink_Process(); assert(!visible); /* clock wrap */
  puts("tilt receiver: duplicate/CRC rejection, timeout, sensor validity, reset retry/ack/timeout and wrap passed");
  return 0;
}
'''
with tempfile.TemporaryDirectory() as directory:
    c = Path(directory) / "receiver.c"
    exe = Path(directory) / "receiver.exe"
    c.write_text(prefix + source + suffix)
    subprocess.run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-I", str(ROOT / "Firmware/Common"), str(c), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

# Exercise the actual StdPeriph peak/reset state without touching its PID.
sender = (ROOT / "Firmware/LevelingBoard/Robot/tilt_sender.c").read_text()
sender = "\n".join(line for line in sender.splitlines() if not line.startswith("#include"))
for name in ("TiltSender_Init", "UART4_IRQHandler"):
    start = sender.index("void " + name + "(")
    body = sender.index("{", start)
    end, depth = body + 1, 1
    while depth:
        depth += (sender[end] == "{") - (sender[end] == "}")
        end += 1
    sender = sender[:start] + sender[end:]
# Parser belongs exclusively to the excluded hardware IRQ.
sender = sender.replace("static TiltParser parser;", "")
sender_prefix = r'''
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include "tilt_protocol.h"
static struct { uint32_t CNT; } clock_timer;
#define TIM2 (&clock_timer)
#define UART4 0
#define USART_IT_TXE 0
#define ENABLE 1
static uint32_t __get_PRIMASK(void) { return 0; }
static void __disable_irq(void) {}
static void __set_PRIMASK(uint32_t mask) { (void)mask; }
static void USART_ITConfig(int uart, int it, int enable) { (void)uart; (void)it; (void)enable; }
'''
sender_suffix = r'''
int main(void)
{
  TiltSender_Sample(-12.3f,1); assert(state.current==123 && state.peak==123);
  TiltSender_Sample(5.0f,1); assert(state.current==50 && state.peak==123);
  TiltSender_Sample(0.0f,0); assert(!state.valid && state.peak==123);
  pending_token=123; TiltSender_Sample(2.0f,1);
  assert(state.token==123 && state.valid && state.peak==20);
  pending_token=123; TiltSender_Sample(1.0f,1);
  assert(state.peak==20); /* retransmit must not clear a newly counted peak */
  pending_token=456; TiltSender_Sample(-1.0f,1); assert(state.peak==10);
  tx_busy=0; clock_timer.CNT+=2000; TiltSender_Process();
  assert(tx_busy && tx_pos==0 && TiltCrc(tx,14)==TiltU16(tx+14));
  puts("tilt sender: absolute peak, invalid samples, reset-before-sample and token idempotence passed");
  return 0;
}
'''
with tempfile.TemporaryDirectory() as directory:
    c = Path(directory) / "sender.c"
    exe = Path(directory) / "sender.exe"
    c.write_text(sender_prefix + sender + sender_suffix)
    subprocess.run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-I", str(ROOT / "Firmware/Common"), str(c), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
