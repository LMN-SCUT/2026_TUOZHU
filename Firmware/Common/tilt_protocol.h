#ifndef TILT_PROTOCOL_H
#define TILT_PROTOCOL_H
#include <stdint.h>
#include <string.h>
#define TILT_FRAME_SIZE 16U
#define TILT_DATA 0x11U
#define TILT_RESET 0x12U
#define TILT_BAUD 9600U
/* Wire codec shared by the HAL receiver and StdPeriph sender. */
typedef struct {
  uint8_t type, valid;
  uint16_t seq, current, peak;
  uint32_t token;
} TiltMessage;
typedef struct { uint8_t bytes[TILT_FRAME_SIZE]; uint8_t count; } TiltParser;
static __inline uint16_t TiltCrc(const uint8_t *data, uint8_t size)
{
  uint16_t crc = 0xFFFFU;
  uint8_t i, bit;
  for (i = 0; i < size; ++i) {
    crc ^= (uint16_t)data[i] << 8;
    for (bit = 0; bit < 8; ++bit)
      crc = (uint16_t)((crc & 0x8000U) ? ((uint32_t)crc << 1) ^ 0x1021U : (uint32_t)crc << 1);
  }
  return crc;
}
static __inline uint16_t TiltU16(const uint8_t *p)
{ return (uint16_t)((uint16_t)p[0] | (uint16_t)p[1] << 8); }
static __inline void TiltEncode(uint8_t *b, const TiltMessage *m)
{
  uint16_t crc;
  b[0]=0xA5; b[1]=0x5A; b[2]=m->type;
  b[3]=(uint8_t)m->seq; b[4]=(uint8_t)(m->seq >> 8);
  b[5]=(uint8_t)m->current; b[6]=(uint8_t)(m->current >> 8);
  b[7]=(uint8_t)m->peak; b[8]=(uint8_t)(m->peak >> 8); b[9]=m->valid;
  b[10]=(uint8_t)m->token; b[11]=(uint8_t)(m->token >> 8);
  b[12]=(uint8_t)(m->token >> 16); b[13]=(uint8_t)(m->token >> 24);
  crc=TiltCrc(b,14); b[14]=(uint8_t)crc; b[15]=(uint8_t)(crc >> 8);
}
/* Sliding window recovers after truncation, insertion, noise and CRC errors. */
static __inline int TiltFeed(TiltParser *p, uint8_t byte, TiltMessage *m)
{
  uint8_t *b=p->bytes;
  if (p->count == TILT_FRAME_SIZE) {
    memmove(b,b+1,TILT_FRAME_SIZE-1); p->count--;
  }
  b[p->count++]=byte;
  if (p->count != TILT_FRAME_SIZE || b[0]!=0xA5 || b[1]!=0x5A ||
      (b[2]!=TILT_DATA && b[2]!=TILT_RESET) || TiltCrc(b,14)!=TiltU16(b+14)) return 0;
  m->type=b[2]; m->seq=TiltU16(b+3); m->current=TiltU16(b+5);
  m->peak=TiltU16(b+7); m->valid=b[9];
  m->token=(uint32_t)b[10] | (uint32_t)b[11]<<8 | (uint32_t)b[12]<<16 | (uint32_t)b[13]<<24;
  if (m->valid>1 || m->current>900 || m->peak>900 || m->peak<m->current) return 0;
  if (m->type==TILT_RESET && (!m->token || m->seq || m->current || m->peak || m->valid)) return 0;
  p->count=0;
  return 1;
}
#endif
