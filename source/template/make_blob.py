"""Makes source/editor/blob.cpp and blob.h: an empty flat model (.zdr) and an empty list of models (.ztyp), which Vice Wraps.exe
fills in. Both are based on small files of the game's own, so blob.cpp isn't in this repository: this makes it out of your own copy.

    python make_blob.py <VISE folder> <templates folder> <where to write>

<VISE folder>: https://github.com/letilav0/VISE. Its scripts/stream-prop and scripts/stream-texture read and write the game's formats.
<templates folder>: three files of your own game (build 1.0.2.1), taken out with OpenRAGE and renamed:
    wanted.dr   the model prop_am_ld_wb_decal_wanted
    wanted.typ  the list of models it is in
    fridge.typ  the list of models with mint_2d_sticker_fridge_02a
Needs: pip install numpy pillow opencv-python"""
import sys, struct, pathlib
VISE, T, OUT = (pathlib.Path(p) for p in sys.argv[1:4])
sys.path[:0] = [str(VISE/'scripts/stream-prop'), str(VISE/'scripts/stream-texture')]
import zdr, drawable_write as dw, map_types as mt, rsc8, zdr_slots
from mesh import Mesh
from rhash import mm3_64, joaat
DIFFUSE,DETAIL,SPEC,BUMP=0xC8E8C282,0x739E3D0D,0xC6F46E79,0x1E77BF4C
# small plain textures the game's own props use in the same slots, so nothing of the donor's picture is left
PLAIN={DETAIL:(0x59932052CC65CBEE,0xB2307B84),BUMP:(0x984614F3CA6C6FD5,0x46D71847),SPEC:(0x00CFBD18239C7B54,0x24EA2A37)}

# A drawable of one geometry keeps one box, not one more per geometry: a second would overwrite what follows it.
_boxes=[]
_write_box=dw.write_box
def _one_box(sys_,at,lo,hi):
    _boxes.append(at)
    if len(_boxes)==1: _write_box(sys_,at,lo,hi)
dw.write_box=_one_box

def small_typ(donor):
    """The decal's record in the much smaller file of the fridge stickers."""
    big=mt.Meta((T/'wanted.typ').read_bytes()); _,ps=mt._archetypes(big); at=big.where(mt._find(big,ps,donor))
    d=mt.Meta((T/'fridge.typ').read_bytes()); _,ps=mt._archetypes(d); to=d.where(mt._find(d,ps,'mint_2d_sticker_fridge_02a'))
    size=d.structs[mt.meta_hash('CBaseArchetypeDef')]; assert size==big.structs[mt.meta_hash('CBaseArchetypeDef')]
    d.s[to:to+size[0]]=big.s[at:at+size[0]]
    return bytes(d.s)

CAP=160
def quad(tw,th,u0,v0,u1,v1):
    m=Mesh(); n=(0,-1,0); x,z=tw/2,th/2
    for p,u in (((-x,0,-z),(u0,v1)),((x,0,-z),(u1,v1)),((x,0,z),(u1,v0)),((-x,0,z),(u0,v0))): m.vert(p,n,u)
    m.tri(0,1,2); m.tri(0,2,3); return m
def zdr_of(m,key,nh):
    dr=(T/'wanted.dr').read_bytes(); _boxes.clear()
    return zdr_slots.patch_slots(dw.transplant(dr,(len(dr)-256)|0xB,257,[m],0,None),{DIFFUSE:(key,nh),**PLAIN})
def typ_cap():
    d='prop_am_ld_wb_decal_wanted'; M=mt.Meta(small_typ(d)); arr,ps=mt._archetypes(M); p=mt._find(M,ps,d)
    ib,lb=p&mt.BLOCK_MASK,M.u64(arr)&mt.BLOCK_MASK; size=M.structs[M.blocks[ib-1][0]][0]; at=M.where(p); rec=bytes(M.s[at:at+size])
    off=mt._grow_block(M,ib,size,rec*CAP); base=M.where(ib|off<<20)
    ptr=struct.pack(f'<{CAP}Q',*[ib|(off+i*size)<<20 for i in range(CAP)]); lo=mt._grow_block(M,lb,8,ptr)
    struct.pack_into('<Q',M.s,arr,lb|lo<<20); struct.pack_into('<HH',M.s,arr+8,CAP,CAP)
    F=lambda f:M.field('CBaseArchetypeDef',f)
    return bytes(M.s),base,size,arr+8,{f:F(f) for f in('name','assetName','guid','id','bbMin','bbMax','bsCentre','bsRadius','lodDist')}
if __name__=='__main__':
    z=zdr_of(quad(.1,.1,0,0,1,1),1,2); r=zdr.Resource(z[16:],struct.unpack_from('<I',z,8)[0]&rsc8.SYSTEM_SIZE_MASK); d=zdr.Drawable(r); mo=d.lods[0][0]; g=mo.geometries[0]; S=len(r.sys)+16
    recs=dw.texture_records(r,r.sp(r.sp(d.group+16))); t=recs[DIFFUSE]
    o={'Z_BOX':16+r.sp(mo.at+24),'Z_HASH':16+g.at+48,'Z_VB':S+g.vb.data,'Z_VBLEN':g.vb.count*4,'Z_IB':S+g.ib.data,'Z_IBLEN':g.ib.count*4,'Z_UV':S+g.vb.data+{s[0]:s[1] for s in g.slots}[28],'Z_KEY':16+t+8,'Z_NAMEHASH':16+t-8}
    ty,base,size,cnt,f=typ_cap(); y=mt.resource(ty,0x000B0000,3)
    o.update({'T_REC':16+base,'T_SIZE':size,'T_COUNT':16+cnt,'T_CAP':CAP,**{'F_'+k:v for k,v in f.items()}})
    print(o,len(z),len(y))
    with open(OUT/'blob.h','w') as h:
        h.write('// Made by source/template/make_blob.py.\n#pragma once\n#include <cstdint>\n')
        for k,v in o.items(): h.write(f'constexpr uint32_t {k} = {v}u;\n')
        for n,b in(('kZdr',z),('kZtyp',y)):
            h.write(f'constexpr uint32_t {n}Size = {len(b)}u;\nextern const unsigned char {n}[];\n')
    with open(OUT/'blob.cpp','w') as h:
        h.write('#include "blob.h"\n')
        for n,b in(('kZdr',z),('kZtyp',y)): h.write(f'extern const unsigned char {n}[] = {{'+','.join(map(str,b))+'};\n')
