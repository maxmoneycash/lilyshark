"""Compare the same Cycles frame with CPU and Metal OpenImageDenoise."""
import json,time
from pathlib import Path
import bpy

HERE=Path(__file__).resolve().parent
OUT=HERE/'out/teardown/denoise-benchmark-warm'
OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(HERE/'out/teardown/teardown-16x9-render.blend'))
scene=bpy.context.scene
cp=bpy.context.preferences.addons['cycles'].preferences
cp.compute_device_type='METAL';cp.refresh_devices()
for device in cp.devices:device.use=device.type=='METAL'
scene.cycles.device='GPU'
scene.cycles.samples=64
scene.cycles.denoiser='OPENIMAGEDENOISE'
scene.cycles.use_denoising=True
scene.render.use_persistent_data=True
scene.render.use_motion_blur=False
scene.render.image_settings.file_format='PNG'
scene.frame_set(170)
records=[]
# GPU first: its cold kernel compilation is reported separately in Blender's
# log and makes this a conservative speed comparison under concurrent load.
for index,gpu in enumerate([True,True,False,True]):
    scene.cycles.denoising_use_gpu=gpu
    scene.render.filepath=str(OUT/(str(index)+('-gpu.png' if gpu else '-cpu.png')))
    start=time.perf_counter()
    bpy.ops.render.render(write_still=True)
    records.append({'iteration':index,'denoising_use_gpu':gpu,'seconds':time.perf_counter()-start,
                    'samples':scene.cycles.samples,'frame':scene.frame_current})
    (OUT/'timings.json').write_text(json.dumps(records,indent=2)+'\n')
print('DENOISE BENCHMARK',records,flush=True)
