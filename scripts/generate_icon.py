from PIL import Image, ImageDraw


def main() -> None:
    size = 256
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)

    draw.rounded_rectangle(
        [10, 10, 246, 246],
        radius=48,
        fill=(15, 23, 42, 255),
        outline=(51, 65, 85, 255),
        width=6,
    )
    draw.ellipse([164, 42, 218, 96], fill=(245, 158, 11, 255))
    draw.ellipse([176, 54, 206, 84], fill=(251, 191, 36, 255))

    draw.polygon(
        [(22, 188), (82, 132), (132, 168), (184, 112), (238, 170), (238, 220), (22, 220)],
        fill=(22, 163, 74, 255),
    )
    draw.polygon(
        [(22, 204), (94, 158), (146, 190), (196, 146), (238, 188), (238, 230), (22, 230)],
        fill=(21, 128, 61, 255),
    )
    draw.polygon(
        [(22, 220), (112, 190), (170, 214), (218, 192), (238, 214), (238, 238), (22, 238)],
        fill=(20, 83, 45, 255),
    )
    draw.line(
        [(22, 188), (82, 132), (132, 168), (184, 112), (238, 170)],
        fill=(134, 239, 172, 255),
        width=8,
        joint="curve",
    )

    draw.rounded_rectangle([48, 52, 96, 60], radius=4, fill=(226, 232, 240, 255))
    draw.rounded_rectangle([48, 52, 56, 104], radius=4, fill=(226, 232, 240, 255))
    draw.rounded_rectangle([48, 74, 88, 82], radius=4, fill=(226, 232, 240, 255))
    draw.rounded_rectangle([48, 96, 96, 104], radius=4, fill=(226, 232, 240, 255))

    image.save("assets/easygen.png")
    image.save(
        "assets/easygen.ico",
        sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)],
    )


if __name__ == "__main__":
    main()
