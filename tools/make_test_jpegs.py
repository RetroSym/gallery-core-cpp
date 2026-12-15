#!/usr/bin/env python3
"""Makes the JPEG fixtures for tests/test_exif.cpp (run once, output is committed).
Needs Pillow and piexif. Usage: make_test_jpegs.py OUTDIR"""
import io, sys, os
from PIL import Image
import piexif

out = sys.argv[1]
os.makedirs(out, exist_ok=True)

def pic(w, h, col):
    im = Image.new('RGB', (w, h), col)
    for x in range(0, w, max(1, w // 8)):
        for y in range(h):
            im.putpixel((x, y), (255, 255, 255))
    return im

def thumb_bytes(w, h):
    b = io.BytesIO()
    pic(w, h, (200, 40, 40)).save(b, 'JPEG', quality=80)
    return b.getvalue()

# 1: Nokia-like: big Motorola-order EXIF with IFD1 thumbnail, orientation 6, GPS
z = {"0th": {piexif.ImageIFD.Make: b"Nokia", piexif.ImageIFD.Model: b"808 PureView",
             piexif.ImageIFD.Orientation: 6, piexif.ImageIFD.DateTime: b"2026:12:14 21:30:05"},
     "Exif": {piexif.ExifIFD.DateTimeOriginal: b"2026:12:14 21:30:00",
              piexif.ExifIFD.ExposureTime: (1, 60), piexif.ExifIFD.FNumber: (24, 10),
              piexif.ExifIFD.ISOSpeedRatings: 100, piexif.ExifIFD.FocalLength: (802, 100),
              piexif.ExifIFD.Flash: 16, piexif.ExifIFD.PixelXDimension: 7152,
              piexif.ExifIFD.PixelYDimension: 5368,
              piexif.ExifIFD.MakerNote: b"N" * 30000},
     "GPS": {piexif.GPSIFD.GPSLatitudeRef: b"N", piexif.GPSIFD.GPSLatitude: ((17, 1), (23, 1), (2400, 100)),
             piexif.GPSIFD.GPSLongitudeRef: b"E", piexif.GPSIFD.GPSLongitude: ((78, 1), (29, 1), (0, 1))},
     "1st": {piexif.ImageIFD.JPEGInterchangeFormat: 0, piexif.ImageIFD.JPEGInterchangeFormatLength: 0},
     "thumbnail": thumb_bytes(160, 120)}
b = io.BytesIO()
pic(640, 480, (30, 90, 160)).save(b, 'JPEG', quality=70, exif=piexif.dump(z))
open(os.path.join(out, 'nokia_exif.jpg'), 'wb').write(b.getvalue())

# 2: no EXIF at all, progressive
b = io.BytesIO()
pic(320, 200, (30, 160, 90)).save(b, 'JPEG', progressive=True)
open(os.path.join(out, 'plain_progressive.jpg'), 'wb').write(b.getvalue())

# 3: Intel order, no thumbnail, south/west GPS
z = {"0th": {piexif.ImageIFD.Make: b"Test ", piexif.ImageIFD.Orientation: 3},
     "Exif": {piexif.ExifIFD.ISOSpeedRatings: 800},
     "GPS": {piexif.GPSIFD.GPSLatitudeRef: b"S", piexif.GPSIFD.GPSLatitude: ((33, 1), (52, 1), (0, 1)),
             piexif.GPSIFD.GPSLongitudeRef: b"W", piexif.GPSIFD.GPSLongitude: ((70, 1), (30, 1), (0, 1))}}
raw = piexif.dump(z)
b = io.BytesIO()
pic(100, 60, (90, 90, 90)).save(b, 'JPEG', exif=raw)
data = b.getvalue()
open(os.path.join(out, 'intel_nothumb.jpg'), 'wb').write(data)
print("ok")
