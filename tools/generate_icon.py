#!/usr/bin/env python3
"""Generate clean 128x128 plugin Resources/Icon128.png for LaserPointer."""

from pathlib import Path
from PIL import Image, ImageDraw


def draw_icon(size: int = 512) -> Image.Image:
    """Render a crisp FICSIT-styled laser pointer beam & target reticle icon."""
    img = Image.new("RGBA", (size, size), (17, 20, 26, 255))
    draw = ImageDraw.Draw(img, "RGBA")

    for inset, col in [
        (0, (17, 20, 26, 255)),
        (16, (22, 26, 33, 255)),
        (36, (27, 32, 41, 255)),
    ]:
        draw.rounded_rectangle(
            [inset, inset, size - inset - 1, size - inset - 1],
            radius=max(12, 44 - inset // 2),
            fill=col,
        )

    draw.rounded_rectangle([18, 18, size - 19, size - 19], radius=38, outline=(62, 70, 84, 255), width=4)

    # Subtle target reticle in upper-right
    tx, ty = 374, 138
    for radius, alpha in [(84, 45), (56, 95), (30, 150)]:
        draw.ellipse(
            [tx - radius, ty - radius, tx + radius, ty + radius],
            outline=(250, 96, 24, alpha),
            width=4,
        )
    draw.line([(tx - 102, ty), (tx - 44, ty)], fill=(250, 118, 36, 175), width=4)
    draw.line([(tx + 44, ty), (tx + 102, ty)], fill=(250, 118, 36, 175), width=4)
    draw.line([(tx, ty - 102), (tx, ty - 44)], fill=(250, 118, 36, 175), width=4)
    draw.line([(tx, ty + 44), (tx, ty + 102)], fill=(250, 118, 36, 175), width=4)

    # Emitter nozzle in lower-left
    sx, sy = 104, 408
    ex, ey = tx, ty

    # Outer additive-style glow halo along beam
    draw.line([(sx + 26, sy - 26), (ex, ey)], fill=(250, 82, 12, 70), width=46)
    draw.line([(sx + 26, sy - 26), (ex, ey)], fill=(255, 118, 30, 145), width=24)
    # Hot white beam core
    draw.line([(sx + 26, sy - 26), (ex, ey)], fill=(255, 246, 232, 255), width=9)

    # Impact dot glow
    draw.ellipse([ex - 34, ey - 34, ex + 34, ey + 34], fill=(250, 96, 20, 120))
    draw.ellipse([ex - 18, ey - 18, ex + 18, ey + 18], fill=(255, 168, 86, 220))
    draw.ellipse([ex - 8, ey - 8, ex + 8, ey + 8], fill=(255, 255, 255, 255))

    # Stylized FICSIT build-gun/laser emitter barrel
    barrel = [
        (60, 418),
        (134, 344),
        (168, 378),
        (94, 452),
    ]
    draw.polygon(barrel, fill=(56, 63, 76, 255), outline=(140, 152, 172, 255))
    tip = [
        (118, 360),
        (138, 340),
        (172, 374),
        (152, 394),
    ]
    draw.polygon(tip, fill=(242, 148, 34, 255), outline=(255, 204, 128, 255))

    return img


def main() -> None:
    repo = Path(__file__).resolve().parent.parent
    res_dir = repo / "LaserPointer" / "Resources"
    res_dir.mkdir(parents=True, exist_ok=True)

    icon_512 = draw_icon(512)
    icon_128 = icon_512.resize((128, 128), Image.Resampling.LANCZOS)
    out_path = res_dir / "Icon128.png"
    icon_128.save(out_path)
    print(f"Generated {out_path}")


if __name__ == "__main__":
    main()
