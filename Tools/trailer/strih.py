import bpy, os, sys
src, out, kbit = sys.argv[-3], sys.argv[-2], int(sys.argv[-1])
FONT=os.environ["UE_ROOT"]+r"\Engine\Content\Slate\Fonts\Roboto-Black.ttf"
FONT2=os.environ["UE_ROOT"]+r"\Engine\Content\Slate\Fonts\Roboto-Bold.ttf"
s=bpy.context.scene
s.render.resolution_x,s.render.resolution_y,s.render.resolution_percentage=1920,1080,100
s.render.fps=30; s.frame_start,s.frame_end=0,1499
s.view_settings.view_transform='Standard'; s.sequencer_colorspace_settings.name='sRGB'
ed=s.sequence_editor_create(); st=ed.strips
ch=[1]
def clip(name,at,n,off=0,scale=1.0,speed=1):
    d=os.path.join(src,name); fs=sorted(f for f in os.listdir(d) if f.endswith('.jpg'))[off:][::speed][:n]
    assert len(fs)==n,(name,len(fs),n)
    ch[0]=1+ch[0]%2
    x=st.new_image(name,os.path.join(d,fs[0]),ch[0],at)
    for f in fs[1:]: x.elements.append(f)
    x.frame_final_duration=n; x.transform.scale_x=x.transform.scale_y=scale
    return x
def fx(kind,at,n,channel):
    try: return st.new_effect(name=kind,type=kind,channel=channel,frame_start=at,length=n)
    except TypeError: return st.new_effect(name=kind,type=kind,channel=channel,frame_start=at,frame_end=at+n)
def text(t,at,n,size=76,y=.13,x=.06,font=FONT,color=(1,1,1,1),channel=6,align='LEFT',move=True):
    e=fx('TEXT',at,n,channel); e.text=t; e.font=bpy.data.fonts.load(font,check_existing=True); e.font_size=size; e.color=color
    e.location=(x,y); e.anchor_x=align; e.anchor_y='CENTER'; e.alignment_x=align
    e.use_shadow=True; e.shadow_color=(0,0,0,.85); e.shadow_blur=.35; e.shadow_offset=.05
    e.blend_type='ALPHA_OVER'
    for f,a in ((at,0),(at+5,1),(at+n-6,1),(at+n-1,0)): e.blend_alpha=a; e.keyframe_insert('blend_alpha',frame=f)
    if move:
        for f,v in ((at,x-.02),(at+9,x)): e.location[0]=v; e.keyframe_insert('location',index=0,frame=f)
    return e
def flat(color,at,n,channel,keys):
    e=fx('COLOR',at,n,channel); e.color=color; e.blend_type='ALPHA_OVER'
    for f,a in keys: e.blend_alpha=a; e.keyframe_insert('blend_alpha',frame=f)
clip('hall',0,60); clip('dig',60,120); clip('drill',180,60,9); clip('line',240,120)
clip('belt',360,60); clip('fire',420,60); clip('grand',480,120); clip('robot',600,60); clip('swarm',660,60)
clip('menu',720,30,30,1.12); clip('menu',750,30,60,1.12); clip('menu',780,30,90,1.12); clip('menu',810,30,90,1.12); clip('blast',840,60,11); clip('fall',900,60,9); clip('west',960,120)
clip('bit',1080,15); clip('press',1095,15); clip('belt',1110,15,45); clip('fire',1125,15,45)
clip('feed',1140,60); clip('out',1200,120); clip('card',1320,180)
flat((0,0,0),0,30,4,((0,1),(25,0)))
flat((1,1,1),1320,40,4,((1320,1),(1355,0)))
flat((.05,.10,.10),1320,180,3,((1320,.0),(1350,.62),(1460,.62),(1499,1)))
text('Začínáš jen s krumpáčem.',68,106)
text('Pak postavíš první linku.',246,108)
text('A najednou řídíš celou továrnu.',484,112)
text('Roboti dřou za tebe.',604,112)
text('S kámošem obchoduješ a smlouváš.',780,60,76,y=.16,x=.5,align='CENTER',move=False)
text('Hora se brání.',846,110)
text('A kámoš staví hned vedle.',964,112)
text('Kdo bude venku první?',1146,78,88,y=.12,x=.5,align='CENTER',move=False)
text('Kopeme, kámo!',1350,150,190,y=.56,x=.5,align='CENTER',move=False,color=(.96,.71,.15,1),channel=7)
text('Továrna 1 na 1 pro dva hráče',1372,128,70,y=.385,x=.5,align='CENTER',move=False,font=FONT2,channel=8)
snd=st.new_sound('hudba',os.path.join(src,'hudba.wav'),10,0)
r=s.render
if hasattr(r.image_settings,'media_type'): r.image_settings.media_type='VIDEO'
r.image_settings.file_format='FFMPEG'
f=r.ffmpeg; f.format='MPEG4'; f.codec='H264'; f.audio_codec='AAC'; f.audio_bitrate=192; f.audio_mixrate=48000; f.gopsize=30
if kbit: f.constant_rate_factor='NONE'; f.video_bitrate=kbit; f.maxrate=kbit*2; f.minrate=0; f.buffersize=kbit*2; f.ffmpeg_preset='BEST'
if kbit: f.codec='H265'; f.audio_bitrate=160
else: f.constant_rate_factor='HIGH'; f.ffmpeg_preset='GOOD'
r.filepath=out; r.use_file_extension=False
bpy.ops.render.render(animation=True)
# check pictures
for q in (30,120,200,300,390,540,640,690,760,790,820,860,925,1020,1100,1170,1235,1260,1400,1440):
    pass
print('DONE',os.path.getsize(out))
