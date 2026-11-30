import bpy,json,bmesh,math,mathutils
R=json.load(open('/tmp/cutmap/regions.json'))
R={z:{int(k):v for k,v in d.items()} for z,d in R.items()}
mx={z:(max(d.values()) if d else 1) for z,d in R.items()}
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.obj_import(filepath='/tmp/cc-dl/mpfb2/src/mpfb/data/3dobjs/base.obj',use_split_groups=True)
objs=[o for o in bpy.context.scene.objects if o.type=='MESH']
body=[o for o in objs if o.name.lower().startswith('body')][0]
for o in objs:
    if o!=body: bpy.data.objects.remove(o)
me=body.data
# vertex indices: obj split groups re-index; map by position to original? use original obj vertex order
verts=[tuple(map(float,l.split()[1:4])) for l in open('/tmp/cc-dl/mpfb2/src/mpfb/data/3dobjs/base.obj') if l.startswith('v ')]
pos2i={tuple(round(c,5) for c in v):i for i,v in enumerate(verts)}
mw=body.matrix_world
def orig(v):
    return pos2i.get(tuple(round(c,5) for c in v.co))
# blender obj import converts Y-up to Z-up: co=(x,-z,y). handle by trying both
test=me.vertices[0].co
conv=lambda c:(c.x,c.z,-c.y)
if orig(me.vertices[0]) is None:
    def orig(v): return pos2i.get(tuple(round(x,5) for x in conv(v.co)))
oi=[orig(v) for v in me.vertices]
bpy.context.view_layer.objects.active=body
for o in bpy.context.scene.objects: o.select_set(o==body)
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
print('mapped',sum(i is not None for i in oi),len(oi))
# neck height: head region verts min z
headz=[v.co.z for v,i in zip(me.vertices,oi) if i in R['testa'] or i in R['naso']]
zmin=min(v.co.z for v,i in zip(me.vertices,oi) if i in R['naso'])
zchin=min(v.co.z for v,i in zip(me.vertices,oi) if i in R['mandibola'] and R['mandibola'][i]/mx['mandibola']>0.3 and abs(v.co.x)<0.02) if True else 0
print('zchin',zchin,'range',min(v.co.z for v in me.vertices),max(v.co.z for v in me.vertices)); print('nose z',min(v.co.z for v,i in zip(me.vertices,oi) if i in R['naso']),max(v.co.z for v,i in zip(me.vertices,oi) if i in R['naso']))
cols={'calotta':(0.75,0.75,0.75),'occhi':(0.2,0.5,1),'naso':(1,0.3,0.2),'bocca':(1,0.85,0.1),'mandibola':(0.3,0.85,0.3),'orecchie':(0.8,0.3,0.9),'collo':(0.35,0.35,0.35)}
def zone(i,co):
    x=abs(co.x); y=co.z; z=-co.y
    if 6.80<=y<=7.10 and x < 0.12+0.10*(7.10-y)/0.30 and z>1.2: return 'naso'
    if 6.98<=y<=7.62 and x<0.60 and z>0.95: return 'occhi'
    if 6.48<=y<6.80 and x<0.27 and z>1.2: return 'bocca'
    if x>0.62 and 6.70<=y<=7.50 and -0.05<=z<=0.75: return 'orecchie'
    if 6.05<=y<6.98 and x<0.70 and z>0.75: return 'mandibola'
    if y<6.10: return 'collo'
    return 'calotta'
bm=bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
top=max(v.co.z for v in me.vertices)
keep_z=5.6
fz={}
for f in bm.faces:
    c=f.calc_center_median()
    if c.z<keep_z: continue
    zs=collections_counter={}
    for v in f.verts:
        z=zone(oi[v.index] if oi[v.index] is not None else -1, v.co)
        zs[z]=zs.get(z,0)+1
    fz[f.index]=max(zs,key=zs.get)
# delete below
bmesh.ops.delete(bm,geom=[f for f in bm.faces if f.index not in fz],context='FACES')
bm.faces.ensure_lookup_table()
# material per zone
names=list(cols)
for n in names:
    m=bpy.data.materials.new(n); m.diffuse_color=(*cols[n],1)
    m.use_nodes=True; m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(*cols[n],1)
    me.materials.append(m)
# reassign after delete: recompute by center
for f in bm.faces:
    zs={}
    for v in f.verts:
        z=zone(oi[v.index] if v.index<len(oi) and oi[v.index] is not None else -1, v.co)
        zs[z]=zs.get(z,0)+1
    f.material_index=names.index(max(zs,key=zs.get))
bm.to_mesh(me); bm.free()
stats={}
for p in me.polygons: stats[names[p.material_index]]=stats.get(names[p.material_index],0)+1
print(stats)
json.dump(stats,open('/tmp/cutmap/stats.json','w'))
# camera/render
bb=[body.matrix_world@v.co for v in me.vertices]
cz=sum(v.z for v in bb)/len(bb); cx=0; cy=sum(v.y for v in bb)/len(bb)
sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.device='CPU'; sc.cycles.samples=16
sc.world=None
sc.render.resolution_x=800; sc.render.resolution_y=800
w=bpy.data.worlds.new('w'); w.use_nodes=True; w.node_tree.nodes['Background'].inputs[1].default_value=1.0; w.node_tree.nodes['Background'].inputs[0].default_value=(0.9,0.9,0.9,1); sc.world=w
cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=(top-keep_z)*1.15
co=bpy.data.objects.new('cam',cam); sc.collection.objects.link(co); sc.camera=co
center=mathutils.Vector((0,cy,(top+keep_z)/2))
import os
for name,ang in [('fronte',0),('tre_quarti',35),('profilo',90)]:
    a=math.radians(ang); d=3
    co.location=center+mathutils.Vector((d*math.sin(a),-d*math.cos(a),0))
    co.rotation_euler=(math.radians(90),0,a)
    sc.render.filepath=f'/tmp/cutmap/mappa_tagli_mpfb_{name}.png'
    bpy.ops.render.render(write_still=True)
# wireframe overlay version front
bpy.ops.wm.save_as_mainfile(filepath='/tmp/cutmap/mappa_tagli_mpfb.blend')
