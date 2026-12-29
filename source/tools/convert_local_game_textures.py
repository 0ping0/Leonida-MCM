"""Decode the user-extracted GTA UI dictionaries for a private local MCM skin.
Requires Pillow. Use only assets extracted from your own game files. Do not
redistribute generated art or include it with a public mod distribution.
"""
import argparse, io, pathlib, struct, zlib
from PIL import Image

MAX_FILE=32*1024*1024
MAX_OUTPUT=64*1024*1024
def streams(path):
    if path.stat().st_size>MAX_FILE: raise ValueError("input too large")
    rest=path.read_bytes()
    chunks=[];total=0
    while rest:
        rest=rest.lstrip(b'\0')
        if not rest:break
        z=zlib.decompressobj()
        block=z.decompress(rest,MAX_OUTPUT-total+1)
        if not z.eof or len(block)>MAX_OUTPUT-total:raise ValueError("invalid or oversized resource")
        total+=len(block);chunks.append(block);rest=z.unused_data
        if len(chunks)>32:raise ValueError("too many chunks")
    if len(chunks)<2:raise ValueError("missing virtual/graphics blocks")
    return chunks[0],b''.join(chunks[1:])
def descriptor(v,name):
    pos=v.find(name.encode()+b'\0')
    if pos<8:raise ValueError("texture not found: "+name)
    needle=struct.pack('<Q',0x50000000+pos-8)
    hits=[i for i in range(len(v)) if v.startswith(needle,i)]
    if len(hits)!=1:raise ValueError("texture descriptor ambiguous")
    i=hits[0]
    if i<24 or i+16>len(v):raise ValueError("invalid texture descriptor")
    offset=struct.unpack_from('<Q',v,i-24)[0]-0x60000000
    w,h=struct.unpack_from('<HH',v,i+8)
    fmt=v[i+15]
    if offset<0 or offset%4096 or w<1 or h<1 or w>2048 or h>2048 or fmt not in (71,77,98):
        raise ValueError("unsupported texture descriptor")
    return offset,w,h,fmt
def untile(g,w,h,fmt):
    block=8 if fmt==71 else 16
    nx,ny=(w+3)//4,(h+3)//4
    # Verified for the requested 4KiB tiled images (BC1/BC3/BC7).
    pat=[0,0,0,1,-1,-2,2,3,-3,4,-4,5] if block==8 else [0,0,0,0,-1,-2,1,2,-3,3,-4,4]
    tx,ty=(32,16) if block==8 else (16,16)
    out=bytearray()
    for y in range(ny):
        for x in range(nx):
            at=((y//ty)*((nx+tx-1)//tx)+x//tx)*4096
            for bit,p in enumerate(pat):
                if p>0:at|=((x%tx>>(p-1))&1)<<bit
                elif p<0:at|=((y%ty>>(-p-1))&1)<<bit
            if at+block>len(g):raise ValueError("out-of-range graphics block")
            out+=g[at:at+block]
    return bytes(out)
def decode(w,h,fmt,raw):
    fourcc={71:b'DXT1',77:b'DXT5',98:b'DX10'}[fmt]
    header=struct.pack('<7I',124,0x81007,h,w,len(raw),0,1)+bytes(44)
    header+=struct.pack('<II4s5I',32,4,fourcc,0,0,0,0,0)
    header+=struct.pack('<5I',0x1000,0,0,0,0)
    if fmt==98:header+=struct.pack('<5I',98,3,0,1,0)
    return Image.open(io.BytesIO(b'DDS '+header+raw)).convert('RGBA')
def texture(resource,name,expected):
    v,g=resource;offset,w,h,fmt=descriptor(v,name)
    if (w,h,fmt)!=expected:raise ValueError("unexpected texture size/format: "+name)
    return decode(w,h,fmt,untile(g[offset:],w,h,fmt))
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--tabs',required=True,type=pathlib.Path)
    p.add_argument('--controls',required=True,type=pathlib.Path)
    p.add_argument('--screens',required=True,type=pathlib.Path)
    p.add_argument('--out',required=True,type=pathlib.Path);a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    tabs,controls,screens=map(streams,[a.tabs,a.controls,a.screens])
    for name,file,resource,shape in [
        ('selection_arrow_left','arrow_left.rgba',tabs,(64,64,77)),
        ('selection_arrow_right','arrow_right.rgba',tabs,(64,64,77)),
        ('slider_nub','slider_nub.rgba',controls,(12,44,71)),
        ('menu_item_en_selected','row_selected.rgba',screens,(960,128,98))]:
        im=texture(resource,name,shape)
        if name=='menu_item_en_selected':
            # Verified stock EN texture of build 1.0.2.1: remove the baked
            # language name in its opaque white area, preserve original
            # diagonal alpha gradient and outer boundaries.
            im.paste((249,249,249,255),(24,32,208,104))
            if any(min(r,g,b)<240 and alpha>200 for r,g,b,alpha in im.getdata()):
                raise ValueError("unremoved baked label or changed source")
        (a.out/file).write_bytes(im.tobytes())
        print(file,im.size)
if __name__=='__main__':main()
