"""Prepare the self-contained LVGL Pro project from controllers/assets."""

from pathlib import Path
import shutil

from PIL import Image


CONTROLLERS = Path(__file__).resolve().parents[1]
ASSETS = CONTROLLERS / "assets"
UI = CONTROLLERS / "main-controller/main/drivers/display/ui"


def main() -> None:
    images = UI / "images"
    for directory in ("icons", "cards"):
        destination = images / "source" / directory
        destination.mkdir(parents=True, exist_ok=True)
        for source in (ASSETS / directory).iterdir():
            shutil.copy2(source, destination / source.name)

    fonts = UI / "fonts"
    fonts.mkdir(exist_ok=True)
    for source in (ASSETS / "fonts").iterdir():
        shutil.copy2(source, fonts / source.name)

    with Image.open(ASSETS / "icons/capsule.png") as source:
        capsule = source.convert("RGBA")
    channels: list[Image.Image] = []
    # Preserve antialiasing while tinting the cup's cream/brown palette blue.
    for channel, dark, light, blue_dark, blue_light in zip(
        "RGB", (37, 36, 33), (255, 241, 199), (25, 77, 95), (215, 245, 254)
    ):
        lookup = [
            max(0, min(255, round(blue_dark + (value - dark) * (blue_light - blue_dark) / (light - dark))))
            for value in range(256)
        ]
        channels.append(capsule.getchannel(channel).point(lookup))
    channels.append(capsule.getchannel("A"))
    Image.merge("RGBA", tuple(channels)).save(images / "source/icons/capsule_blue.png")

    for name, size in (("logo_boot", 264), ("logo_header", 40)):
        with Image.open(ASSETS / "logo.png") as source:
            logo = source.convert("RGBA")
        logo.thumbnail((size, size), Image.Resampling.LANCZOS)
        background = Image.new("RGB", (size, size), (7, 62, 45))
        background.paste(logo, ((size - logo.width) // 2, (size - logo.height) // 2), logo)
        background.save(images / f"{name}.png")


if __name__ == "__main__":
    main()
