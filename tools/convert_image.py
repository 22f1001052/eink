#!/usr/bin/env python3
"""Convert an image to a Waveshare 4.01-inch (F) 7-color frame."""

import argparse
from array import array
from pathlib import Path

from PIL import Image, ImageEnhance, ImageOps

WIDTH, HEIGHT = 640, 400
PALETTE = (
    (0, 0, 0),        # 0 black
    (255, 255, 255),  # 1 white
    (0, 255, 0),      # 2 green
    (0, 0, 255),      # 3 blue
    (255, 0, 0),      # 4 red
    (255, 255, 0),    # 5 yellow
    (255, 128, 0),    # 6 orange
)


def enhance(
    image: Image.Image,
    contrast: float,
    saturation: float,
    sharpness: float,
    auto_contrast: bool,
) -> Image.Image:
    if auto_contrast:
        image = ImageOps.autocontrast(image, cutoff=1)
    image = ImageEnhance.Color(image).enhance(saturation)
    image = ImageEnhance.Contrast(image).enhance(contrast)
    return ImageEnhance.Sharpness(image).enhance(sharpness)


def prepare(
    source: Path,
    crop: bool,
    contrast: float,
    saturation: float,
    sharpness: float,
    auto_contrast: bool,
) -> Image.Image:
    image = ImageOps.exif_transpose(Image.open(source)).convert("RGBA")
    background = Image.new("RGBA", image.size, "white")
    image = Image.alpha_composite(background, image).convert("RGB")
    if crop:
        image = ImageOps.fit(image, (WIDTH, HEIGHT), Image.Resampling.LANCZOS)
        return enhance(image, contrast, saturation, sharpness, auto_contrast)
    image.thumbnail((WIDTH, HEIGHT), Image.Resampling.LANCZOS)
    image = enhance(image, contrast, saturation, sharpness, auto_contrast)
    canvas = Image.new("RGB", (WIDTH, HEIGHT), "white")
    canvas.paste(image, ((WIDTH - image.width) // 2, (HEIGHT - image.height) // 2))
    return canvas


def nearest_color(r: float, g: float, b: float) -> int:
    return min(
        range(len(PALETTE)),
        key=lambda i: (r - PALETTE[i][0]) ** 2
        + (g - PALETTE[i][1]) ** 2
        + (b - PALETTE[i][2]) ** 2,
    )


def convert(image: Image.Image, dither: bool) -> bytes:
    work = array("f", (value for value in image.tobytes()))
    codes = bytearray(WIDTH * HEIGHT)

    for y in range(HEIGHT):
        for x in range(WIDTH):
            pixel = y * WIDTH + x
            offset = pixel * 3
            old = tuple(max(0.0, min(255.0, work[offset + c])) for c in range(3))
            code = nearest_color(*old)
            codes[pixel] = code

            if not dither:
                continue
            chosen = PALETTE[code]
            error = tuple(old[c] - chosen[c] for c in range(3))
            for nx, ny, weight in (
                (x + 1, y, 7 / 16),
                (x - 1, y + 1, 3 / 16),
                (x, y + 1, 5 / 16),
                (x + 1, y + 1, 1 / 16),
            ):
                if 0 <= nx < WIDTH and ny < HEIGHT:
                    neighbor = (ny * WIDTH + nx) * 3
                    for c in range(3):
                        work[neighbor + c] += error[c] * weight

    packed = bytearray(WIDTH * HEIGHT // 2)
    for i in range(0, len(codes), 2):
        packed[i // 2] = (codes[i] << 4) | codes[i + 1]
    return bytes(packed)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path, help="PNG, JPEG, or other Pillow image")
    parser.add_argument("output", nargs="?", type=Path, help="output .bin path")
    parser.add_argument("--contain", action="store_true", help="letterbox instead of center-cropping")
    parser.add_argument("--no-dither", action="store_true", help="disable Floyd-Steinberg dithering")
    parser.add_argument("--contrast", type=float, default=1.25, help="contrast multiplier (default: 1.25)")
    parser.add_argument("--saturation", type=float, default=1.45, help="color multiplier (default: 1.45)")
    parser.add_argument("--sharpness", type=float, default=1.15, help="sharpness multiplier (default: 1.15)")
    parser.add_argument(
        "--no-auto-contrast",
        action="store_true",
        help="disable automatic black/white point adjustment",
    )
    args = parser.parse_args()

    output = args.output or args.input.with_suffix(".bin")
    if output.suffix.lower() != ".bin":
        parser.error("output filename must end in .bin")
    if min(args.contrast, args.saturation, args.sharpness) < 0:
        parser.error("enhancement multipliers cannot be negative")
    image = prepare(
        args.input,
        not args.contain,
        args.contrast,
        args.saturation,
        args.sharpness,
        not args.no_auto_contrast,
    )
    frame = convert(image, not args.no_dither)
    output.write_bytes(frame)
    print(f"Wrote {output} ({len(frame):,} bytes)")


if __name__ == "__main__":
    main()
