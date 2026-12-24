import bpy,os,sys
src,out=sys.argv[-2],sys.argv[-1]; s=bpy.context.scene; s.render.resolution_x,s.render.resolution_y,s.render.resolution_percentage=1280,720,100
s.view_settings.view_transform='Standard'; st=s.sequence_editor_create().strips
i=st.new_image('b',src+'/robot/0012.jpg',1,1); i.transform.scale_x=i.transform.scale_y=.667*1.0
for t,size,y,c in (('Kopeme, kámo!',150,.86,(.96,.71,.15,1)),('Továrna 1 na 1',74,.70,(1,1,1,1))):
    e=st.new_effect(name=t,type='TEXT',channel=2 if size>100 else 3,frame_start=1,length=5); e.text=t; e.font=bpy.data.fonts.load(os.environ["UE_ROOT"]+r"\Engine\Content\Slate\Fonts\Roboto-Black.ttf",check_existing=True)
    e.font_size=size; e.color=c; e.location=(.04,y); e.anchor_x='LEFT'; e.anchor_y='CENTER'; e.alignment_x='LEFT'; e.use_outline=True; e.outline_width=.05; e.outline_color=(.03,.06,.06,1); e.blend_type='ALPHA_OVER'
s.render.image_settings.file_format='JPEG'; s.render.image_settings.quality=93; s.render.filepath=out; s.frame_set(1); bpy.ops.render.render(write_still=True)
