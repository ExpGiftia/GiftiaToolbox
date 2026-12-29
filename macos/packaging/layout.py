# Loaded by dmgbuild, with the macos directory as the working directory.
import os

app = defines["app"]
files = [app]
symlinks = {"Applications": "/Applications"}
icon_locations = {"GiftiaToolbox.app": (150, 196), "Applications": (450, 196)}
window_rect = ((160, 130), (600, 332))
icon_size = 108
text_size = 13
background = os.path.abspath("build/installer.png")
icon = os.path.join(app, "Contents/Resources/Giftia.icns")
format = "UDZO"
compression_level = 9
