"""A stock-styled page for the embedded Panel Foundry Python host."""

from wrsr_gui import MenuStock, connect

gui = connect()
PAGE = "foundry.example.python-styled-menu"


def draw(frame):
    column = gui.main_menu_column()
    if column is None:
        return
    scale = column.height / 430
    left = column.x + 16 * scale
    top = column.content_y + 8 * scale
    size = 38 * scale
    gui.draw_menu_stock(MenuStock.COLUMN, column.x, column.y, column.width, column.height)
    gui.menu_heading(column.x + column.width / 2, column.heading_y, "Python example")

    hover = left <= frame.pointer_x < left + size and top <= frame.pointer_y < top + size
    gui.draw_menu_stock(MenuStock.PREVIOUS, left, top, size, size,
                        0xffffdcab if hover else 0xffffffff)
    if frame.escape_pressed or (hover and frame.clicked):
        gui.close_main_menu_page()
        return
    frame.text(left, top + 58 * scale, 0xff743723, "This page is drawn from a Python callback.")


if gui.supports("main_menu_column"):
    if not gui.add_canvas(PAGE, draw) or not gui.add_main_menu_entry(
        PAGE, lambda game: "Python style example", lambda game: gui.open_main_menu_page(PAGE),
        after_workshop=True,
    ):
        gui.log("could not register Python style example")
else:
    gui.log("Python style example requires Panel Foundry 0.4.2 and its updated Python host")
