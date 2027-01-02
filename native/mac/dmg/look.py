"""look.py VOLUME OUT : writes OUT, the .DS_Store that tells Finder how to show the disk image mounted at VOLUME."""
import sys

from ds_store import DSStore
from mac_alias import Alias

volume, out = sys.argv[1:]
WINDOW = "{{200, 140}, {660, 656}}"  # the picture, and 32 for the title bar

with DSStore.open(out, "w+") as store:
    store["."]["vSrn"] = ("long", 1)
    store["."]["bwsp"] = {
        "WindowBounds": WINDOW,
        "ShowSidebar": False,
        "ShowToolbar": False,
        "ShowStatusBar": False,
        "ShowPathbar": False,
        "ShowTabView": False,
        "ContainerShowSidebar": False,
    }
    store["."]["icvp"] = {
        "viewOptionsVersion": 1,
        "backgroundType": 2,
        "backgroundImageAlias": Alias.for_file(volume + "/Drawslop.app/Contents/Resources/background.tiff").to_bytes(),
        "backgroundColorRed": 1.0,
        "backgroundColorGreen": 1.0,
        "backgroundColorBlue": 1.0,
        "arrangeBy": "none",
        "iconSize": 96.0,
        "textSize": 13.0,
        "gridSpacing": 100.0,
        "gridOffsetX": 0.0,
        "gridOffsetY": 0.0,
        "labelOnBottom": True,
        "showIconPreview": True,
        "showItemInfo": False,
    }
    store["Drawslop.app"]["Iloc"] = (190, 150)
    store["Applications"]["Iloc"] = (470, 150)
