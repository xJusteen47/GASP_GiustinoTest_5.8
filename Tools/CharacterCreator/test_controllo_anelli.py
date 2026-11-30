import bpy, bmesh, mathutils
bpy.ops.wm.open_mainfile(filepath='/tmp/cutmap/mappa_tagli_mpfb.blend')
body=[o for o in bpy.data.objects if o.name.lower().startswith('body')][0]
for o in list(bpy.data.objects):
    if o.type!='MESH' or o!=body: 
        if o.type=='MESH': bpy.data.objects.remove(o)
src=body.copy(); src.data=body.data.copy(); src.name='SRC'; bpy.context.scene.collection.objects.link(src)
bpy.context.view_layer.objects.active=body
for o in bpy.data.objects: o.select_set(o==body)
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.separate(type='MATERIAL'); bpy.ops.object.mode_set(mode='OBJECT')
names={'calotta':'Calotta','occhi':'Occhi','naso':'Naso_A','bocca':'Bocca','mandibola':'Mandibola','orecchie':'Orecchie','collo':'Collo'}
for o in [o for o in bpy.data.objects if o.type=='MESH' and o.name!='SRC']:
    m=o.data.materials[o.data.polygons[0].material_index].name
    o.name=names[m.split('.')[0]]
for o in [o for o in bpy.data.objects if o.type=='MESH' and o.name!='SRC']:
    md=o.modifiers.new('dt','DATA_TRANSFER'); md.object=src; md.use_loop_data=True; md.data_types_loops={'CUSTOM_NORMAL'}; md.loop_mapping='POLYINTERP_NEAREST'
    bpy.context.view_layer.objects.active=o; bpy.ops.object.modifier_apply(modifier='dt')
bpy.data.objects.remove(src)
# global morph on all: width as function of position
for o in [o for o in bpy.data.objects if o.type=='MESH']:
    o.shape_key_add(name='Basis'); k=o.shape_key_add(name='Viso_Larghezza',from_mix=False)
    for i,v in enumerate(o.data.vertices): k.data[i].co=v.co+mathutils.Vector((v.co.x*0.1,0,0))
# good local morph on Naso_A (zero on band)
n=bpy.data.objects['Naso_A']; bm=bmesh.new(); bm.from_mesh(n.data); bm.verts.ensure_lookup_table()
border={v.index for e in bm.edges if e.is_boundary for v in e.verts}; band=set(border)
fr=set(border)
for _ in range(2):
    nx={e.other_vert(bm.verts[i]).index for i in fr for e in bm.verts[i].link_edges}-band; band|=nx; fr=nx
k=n.shape_key_add(name='Naso_Lunghezza',from_mix=False)
for i,v in enumerate(n.data.vertices):
    if i not in band: k.data[i].co=v.co+mathutils.Vector((0,-0.05,0))
# bad variant Naso_B: local morph touching ring
b=n.copy(); b.data=n.data.copy(); b.name='Naso_B'; bpy.context.scene.collection.objects.link(b)
kb=b.data.shape_keys.key_blocks['Naso_Lunghezza']
for i in list(border)[:3]: kb.data[i].co.y-=0.02
bpy.ops.wm.save_as_mainfile(filepath='/tmp/cutmap/test_anelli.blend')
