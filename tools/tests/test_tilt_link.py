"""Host-test the real StdPeriph peak/reset state without touching the PID."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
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
