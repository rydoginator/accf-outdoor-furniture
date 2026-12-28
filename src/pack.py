"""Validate hook records and encode the overlay with the game's LZ11 format."""
from pathlib import Path
import struct
from collections import defaultdict
from build import HOOKS
p=Path(__file__).parent
raw=bytearray((p/'hooks.bin').read_bytes());i=0
for name,addr,want in HOOKS:
 a,w,n=struct.unpack_from('>III',raw,i);i+=12
 assert a == addr,(name,hex(a)) # Original instruction validated by overlay_writes
 block=bytes(raw[i:i+n]);i+=n
 assert len(block)==n and n%8==0 and block[-4:]==b'\0'*4
while raw[i:i+4]==b'\xff'*4:
 _,address,size=struct.unpack_from('>III',raw,i)
 assert size and size%4==0 and i+12+size<=len(raw)
 i+=12+size
assert raw[i:i+12]==bytes(12) and i+12==len(raw)
# Nintendo LZ11. Choose matches with a 4 KiB window and arbitrary length.
def compress(raw):
 # Use a bounded LZ11 back-reference window, as required by the game loader.
 hist=defaultdict(list);o=bytearray([0x11])+len(raw).to_bytes(3,'little');i=0
 while i<len(raw):
  flags=len(o);o.append(0)
  for bit in range(7,-1,-1):
   if i>=len(raw):break
   key=bytes(raw[i:i+3]);best=0;dist=0
   for j in reversed(hist[key]):
    if i-j>4096:break
    k=3
    while i+k<len(raw) and k<65808 and raw[i+k]==raw[j+k]:k+=1
    if k>best:best=k;dist=i-j
   if best>=3:
    o[flags]|=1<<bit;d=dist-1
    if best<=16:o+=bytes([((best-1)<<4)|(d>>8),d&255])
    elif best<=272:
     n=best-17;o+=bytes([n>>4,((n&15)<<4)|(d>>8),d&255])
    else:
     n=best-273;o+=bytes([0x10|(n>>12),(n>>4)&255,((n&15)<<4)|(d>>8),d&255])
    l=best
   else:o.append(raw[i]);l=1
   for j in range(i,i+l):
    if j+3<=len(raw):hist[bytes(raw[j:j+3])].append(j)
   i+=l
 return bytes(o)
# independent decompression test

def decompress(b):
 # Keep an independent decoder here so the generated stream is checked before use.
 n=int.from_bytes(b[1:4],'little');i=4;o=bytearray()
 while len(o)<n:
  f=b[i];i+=1
  for bit in range(7,-1,-1):
   if len(o)>=n:break
   if not f&(1<<bit):o.append(b[i]);i+=1;continue
   x=b[i];i+=1;l=x>>4
   if l==0:l=((x&15)<<4)|(b[i]>>4);l+=17;x=b[i];i+=1
   elif l==1:l=((x&15)<<12)|(b[i]<<4)|(b[i+1]>>4);l+=273;i+=1;x=b[i];i+=1
   else:l+=1
   d=((x&15)<<8)|b[i];i+=1;d+=1
   for _ in range(l):o.append(o[-d])
 return bytes(o)
b=compress(raw);assert decompress(b)==raw
(p/'payload.lz').write_bytes(b);(p/'payload.bin').write_bytes(raw)
print('raw',len(raw),'lz',len(b))
