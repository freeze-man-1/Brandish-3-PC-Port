# profile.py API.json OUT: the classes the game never uses, with everything derived from them (for Godot's build_profile)
import json,sys
api={c['name']:c.get('inherits') for c in json.load(open(sys.argv[1]))['classes']}
off='''TileMap TileMapLayer TileSet TileSetSource TileData Skeleton2D Bone2D SkeletonModification2D SkeletonModificationStack2D PhysicalBone2D Polygon2D Line2D Path2D PathFollow2D
CPUParticles2D GPUParticles2D ParticleProcessMaterial PointLight2D DirectionalLight2D LightOccluder2D OccluderPolygon2D MultiMeshInstance2D MeshInstance2D Parallax2D ParallaxBackground ParallaxLayer
VisibleOnScreenNotifier2D RemoteTransform2D TouchScreenButton AnimatedSprite2D AudioStreamPlayer2D AudioListener2D
AnimationMixer AnimationNode AnimationNodeStateMachinePlayback AnimationNodeStateMachineTransition VideoStreamPlayer VideoStream VideoStreamPlayback
GraphElement GraphEdit CodeEdit CodeHighlighter SyntaxHighlighter ColorPicker ColorPickerButton RichTextLabel RichTextEffect MenuBar VirtualJoystick FoldableContainer FoldableGroup TabBar TabContainer
NinePatchRect ReferenceRect AspectRatioContainer HTTPRequest ShaderGlobalsOverride StatusIndicator'''.split()
bad=[c for c in off if c not in api]
def under(c,s):
    while c:
        if c in s: return True
        c=api.get(c)
    return False
gone=sorted(c for c in api if under(c,set(off)))
keep='''FileDialog ConfirmationDialog AcceptDialog ItemList LineEdit OptionButton PopupMenu Tree SpinBox MenuButton HFlowContainer VBoxContainer HBoxContainer MarginContainer PanelContainer Button Label Sprite2D Node2D
SubViewport CanvasLayer ColorRect TextureRect AudioStreamPlayer AudioStreamGenerator ImageTexture ShaderMaterial Shader ZIPReader HSplitContainer VSplitContainer TextEdit CheckBox Tween Timer Control'''.split()
assert not set(keep)&set(gone), set(keep)&set(gone)
json.dump({"type":"build_profile","disabled_classes":gone},open(sys.argv[2],'w'),indent=1)
print(len(gone),"classes left out; unknown names:",bad)
