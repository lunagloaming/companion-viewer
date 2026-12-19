# dmgbuild settings of the macOS disk image: the login screen's logo and name above the viewer
# and, when it was built, Global Accountant, with the Applications folder below them.
#
#   dmgbuild -s .github/companion/dmg/settings.py -D app=<app> [-D accountant=<app>] <volume name> <dmg>
#
# make-background draws background.png with the same numbers: keep them in step.
import os.path

here = ".github/companion/dmg"  # run it from the top of the checkout
app = defines["app"]
accountant = defines.get("accountant")

files = [app]
symlinks = {"Applications": "/Applications"}
icon_locations = {"Applications": (200, 443)}
if accountant:
    files.append(accountant)
    icon_locations[os.path.basename(app)] = (106, 287)
    icon_locations[os.path.basename(accountant)] = (294, 287)
else:
    icon_locations[os.path.basename(app)] = (200, 287)

format = "UDZO"
filesystem = "HFS+"
background = os.path.join(here, "background.png" if accountant else "background-viewer.png")
window_rect = ((200, 120), (400, 552 + 32))  # the title bar is part of it
default_view = "icon-view"
icon_size = 112
text_size = 13
show_status_bar = show_tab_view = show_toolbar = show_pathbar = show_sidebar = False
