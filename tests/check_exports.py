"""Optional independent decoder checks after FramenoteCoreTests (requires Pillow)."""
from pathlib import Path
import sys
from PIL import Image
folder=Path(sys.argv[1])
gif=Image.open(folder/'transparent.gif')
assert gif.n_frames==2 and gif.info.get('loop')==0
first=gif.convert('RGBA')
assert first.getpixel((0,0))==(255,0,0,255), 'GIF vertically flipped or wrong color'
assert first.getpixel((0,3))==(0,0,255,255)
assert first.getpixel((1,1))[3]==0, 'GIF transparency lost'
gif.seek(1)
second=gif.convert('RGBA')
assert second.getpixel((3,0))==(0,255,0,255)
assert second.getpixel((0,0))[3]==0 and second.getpixel((0,3))[3]==0, 'GIF leaves trails from previous frame'
white=Image.open(folder/'white.gif')
assert 'loop' not in white.info
assert white.convert('RGBA').getpixel((1,1))==(255,255,255,255)
white.seek(1)
assert white.convert('RGBA').getpixel((0,0))==(255,255,255,255)
png=Image.open(folder/'scaled.png').convert('RGBA')
assert png.size==(4,4) and png.getpixel((0,2))==(255,0,0,128)
print('PASS independent PNG/GIF decode: colors, orientation, alpha, disposal, loop, scale')
timing=Image.open(folder/'timing.gif')
duration=0
for i in range(timing.n_frames):
    timing.seek(i)
    duration+=timing.info['duration']
assert timing.n_frames==60 and duration==1000, 'GIF delay rounding changes animation speed'
print('PASS 60 FPS GIF cumulative timing: 60 frames, 1000 ms')
holds=Image.open(folder/'holds.gif')
holds.seek(0); d0=holds.info['duration']; holds.seek(1); d1=holds.info['duration']
assert holds.n_frames==2 and d0==100 and d1==300, 'GIF frame holds not honored'
print('PASS GIF frame holds: 100 ms + 300 ms at 10 FPS')
