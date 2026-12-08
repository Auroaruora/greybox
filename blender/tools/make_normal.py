# Makes a normal map from a colour image, for the "normal" key of a material in asset.json.
#   Blender -b --python blender/tools/make_normal.py -- <colour.png> <normal.png> [strength]
import os
import sys

import bpy
import numpy as np

DEFAULT_STRENGTH = 14.0
DETAIL_SIGMA = 1.0
TONE_SIGMA = 12.0
LUMA = (0.299, 0.587, 0.114)
ZERO_BYTE = 128.0
ONE_BYTE = 127.0


# A Gaussian blur that wraps around the edges, so a tiling image stays tiling.
def blur(values, sigma):
    fy = np.fft.fftfreq(values.shape[0])[:, None]
    fx = np.fft.fftfreq(values.shape[1])[None, :]
    falloff = np.exp(-2.0 * (np.pi * sigma) ** 2 * (fx * fx + fy * fy))
    return np.real(np.fft.ifft2(np.fft.fft2(values) * falloff))


# Dark is low and light is high. The wide blur takes out the overall tone of a plank or a stone,
# so only seams and grain count as height. Rows run from the bottom up, as v does.
def read_height(path):
    image = bpy.data.images.load(os.path.abspath(path))
    width, height = image.size
    pixels = np.array(image.pixels[:], dtype=np.float64).reshape(height, width, 4)
    brightness = pixels[:, :, 0] * LUMA[0] + pixels[:, :, 1] * LUMA[1] + pixels[:, :, 2] * LUMA[2]
    return blur(brightness, DETAIL_SIGMA) - blur(brightness, TONE_SIGMA)


# The normal leans down the slope: (-dh/du, -dh/dv, 1), normalized. Green is up (OpenGL).
def to_normals(height, strength):
    slope_u = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5
    slope_v = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5
    normals = np.dstack([-strength * slope_u, -strength * slope_v, np.ones_like(height)])
    return normals / np.linalg.norm(normals, axis=2, keepdims=True)


# Byte 128 is exactly 0 and byte 255 is +1, as phong.frag reads it.
def save(normals, path):
    height, width = normals.shape[:2]
    pixels = np.ones((height, width, 4))
    pixels[:, :, :3] = np.round(ZERO_BYTE + ONE_BYTE * normals) / 255.0
    image = bpy.data.images.new("normal", width, height, alpha=False)
    image.colorspace_settings.name = "Non-Color"
    image.pixels = pixels.ravel().tolist()
    image.filepath_raw = os.path.abspath(path)
    image.file_format = "PNG"
    image.save()


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    strength = float(args[2]) if len(args) > 2 else DEFAULT_STRENGTH
    normals = to_normals(read_height(args[0]), strength)
    save(normals, args[1])
    tilt = np.degrees(np.arccos(normals[:, :, 2]))
    print("NORMAL %s: strength %g, tilt median %.1f, max %.1f degrees" % (args[1], strength, np.median(tilt), tilt.max()))


main()
