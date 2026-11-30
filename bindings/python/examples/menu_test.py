"""Optional smoke test. Install this script only in a test game."""

from wrsr_gui import connect, log

gui = connect()
PAGE = "python.example.page"


def label(game, index):
    return ("Run callback test", "Return to main menu")[index]


def activate(game, index):
    if index == 0:
        log("native submenu button reached Python")
    else:
        gui.close_main_menu_page()


def open_page(game):
    if gui.open_main_menu_page(PAGE):
        log("Python opened its native menu page")


if not gui.add_main_menu_page(PAGE, lambda game: "Python binding test", lambda game: 2, label, activate):
    raise RuntimeError("could not register Python example menu page")
if not gui.add_main_menu_entry("python.example.entry", lambda game: "Python binding test", open_page):
    raise RuntimeError("could not register Python example menu entry")
