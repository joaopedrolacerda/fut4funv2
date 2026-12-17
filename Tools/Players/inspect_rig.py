from pathlib import Path
import bpy,json,os
from mathutils import Vector
root=Path(__file__).parent
os.chdir(root)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(root/'Manny.fbx'),use_anim=False)
rig=next(o for o in bpy.data.objects if o.type=='ARMATURE')
for o in bpy.data.objects: print(o.name,o.type,o.scale[:],o.dimensions[:])
def simple(v):return tuple(round(x,3) for x in v)
for b in rig.data.bones:
 if b.name.split('_')[0] in ('root','pelvis','spine','neck','head','thigh','calf','upperarm','lowerarm','foot','ball','hand','clavicle') and not b.name.endswith('_r') and len(b.name.split('_'))<=2:print(b.name,simple(rig.matrix_world@b.head_local))
V=[];G={};F=[]
for line in open('base.obj'):
 a=line.split()
 if not a:continue
 if a[0]=='v':V.append(Vector(map(float,a[1:4])))
 if a[0]=='g':g=a[1];G.setdefault(g,set())
 if a[0]=='f':G[g].update(int(i.split('/')[0])-1 for i in a[1:])
for k in G:
 if k.startswith('joint-') and not any(f in k for f in ('toe','finger','joint-r-','tongue','lid','metacarp','hand-')):print(k,simple(sum((V[i] for i in G[k]),Vector())/len(G[k])))
print("range",min(V[i].y for i in G["body"]),max(V[i].y for i in G["body"]))

