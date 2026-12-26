#!/usr/bin/env python3
"""The holiday screens must match docs/halloween.png and docs/newyear.png pixel for pixel. Needs Pillow."""
import os, subprocess, sys, tempfile
from PIL import Image, ImageChops

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
ARGS = ['firmware=20.5.0', 'version=1.9.5', 'product=Nintendo Switch OLED', 'cpu=Nvidia Tegra X1+ SoC',
        'model_code=HEG-001', 'soc_code=T210B01', 'date=12/24/26', 'emmc=64G', 'sd=512G',
        'sec_master=emuMMC (partition)', 'memory=4194304K OK']
failed = 0
for name in ('halloween', 'newyear'):
    with tempfile.TemporaryDirectory() as d:
        raw = os.path.join(d, 'out.rgba')
        subprocess.check_call([os.path.join(root, 'bsnx_cli'), 'monitor=' + name, *ARGS, '--rgba', raw])
        got = Image.frombytes('RGBA', (1280, 720), open(raw, 'rb').read()).convert('RGB')
    want = Image.open(os.path.join(root, 'docs', name + '.png')).convert('RGB')
    box = ImageChops.difference(got, want).getbbox()
    print(name, 'OK' if box is None else 'differs in %s' % (box,))
    failed += box is not None
sys.exit(1 if failed else 0)
