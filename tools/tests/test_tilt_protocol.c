#include "../../Firmware/Common/tilt_protocol.h"
#include <assert.h>
#include <stdio.h>

static int feed(TiltParser *parser, const uint8_t *b, int n, TiltMessage *out)
{ int i, count=0; for(i=0;i<n;i++) count+=TiltFeed(parser,b[i],out); return count; }
int main(void)
{
  TiltMessage in={TILT_DATA,1,65535,123,456,0x12345678U}, out;
  TiltParser parser={{0},0};
  uint8_t wire[16], damaged[16];
  int i, bit;
  assert(TiltCrc((const uint8_t *)"123456789",9)==0x29B1U);
  TiltEncode(wire,&in);
  assert(wire[3]==255 && wire[4]==255 && wire[10]==0x78 && wire[13]==0x12);
  assert(feed(&parser,wire,16,&out)==1);
  assert(out.current==123 && out.peak==456 && out.seq==65535 && out.token==0x12345678U);
  /* Every single-bit corruption must be rejected, followed by recovery. */
  for(i=0;i<16;i++) for(bit=0;bit<8;bit++) {
    parser.count=0; memcpy(damaged,wire,16); damaged[i]^=(uint8_t)(1U<<bit);
    assert(feed(&parser,damaged,16,&out)==0);
    assert(feed(&parser,wire,16,&out)==1);
  }
  parser.count=0;
  assert(feed(&parser,wire,7,&out)==0);
  assert(feed(&parser,(const uint8_t *)"noise",5,&out)==0);
  assert(feed(&parser,wire,16,&out)==1);
  assert(feed(&parser,wire,16,&out)==1);
  in.peak=122; TiltEncode(damaged,&in); assert(feed(&parser,damaged,16,&out)==0);
  in.peak=901; TiltEncode(damaged,&in); assert(feed(&parser,damaged,16,&out)==0);
  in.peak=456; in.valid=2; TiltEncode(damaged,&in); assert(feed(&parser,damaged,16,&out)==0);
  in.type=TILT_RESET; in.valid=0; in.seq=0; in.current=0; in.peak=0;
  TiltEncode(wire,&in); assert(feed(&parser,wire,16,&out)==1);
  in.token=0; TiltEncode(wire,&in); assert(feed(&parser,wire,16,&out)==0);
  puts("tilt protocol: CRC, codec, 128 corruptions, framing recovery and range checks passed");
  return 0;
}
