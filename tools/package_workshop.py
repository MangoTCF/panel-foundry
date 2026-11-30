#!/usr/bin/env python3
"""Build the upload folder, cover and listing text for each Workshop item."""
import argparse
from dataclasses import dataclass
from pathlib import Path
import shutil
import subprocess
import zipfile

from PIL import Image, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parent.parent
WORKSHOP_PAGE = "https://steamcommunity.com/sharedfiles/filedetails/?id="
SOURCE_URL = "https://github.com/MangoTCF/panel-foundry"
LOADER_ID = "3773169177"
PREVIEW_SIZE = 1280

REQUIREMENTS = {
    "english": """Requires the 64-bit Steam game 1.2.0.9 and TesmioLoader 0.4.6. Follow the loader's installation instructions, launch through TesmioLauncher, and enable the plugins there. Remove any loose copy of the same DLL from tesmioloader/plugins so the loader picks up Workshop updates.""",
    "russian": """Нужны 64-битная Steam-версия игры 1.2.0.9 и TesmioLoader 0.4.6. Установите загрузчик по инструкции на его странице, запустите игру через TesmioLauncher и включите плагины. Если вы уже копировали DLL вручную, уберите её из tesmioloader/plugins, чтобы загрузчик брал версию из Мастерской.""",
}


@dataclass(frozen=True)
class Item:
    slug: str
    title: str
    dll: str
    accent: str
    cover: str
    english: str
    russian: str


ITEMS = (
    Item(
        "panel-foundry", "Panel Foundry", "wrsr_gui.dll", "#cc9a67", "Panel\nFoundry",
        """Panel Foundry lets TesmioLoader plugins work with the game's own UI. Add building toolbar buttons or main menu entries, draw a menu page, or hook a popup or another UI call. The repository has a tool that locates these calls in your copy of the game, a map of the UI, and bindings for C, C++, Rust and Python.

Press Ctrl+Shift+I in a republic to inspect a control under the pointer. The inspector shows the addresses of the game's calls when it can identify them.""",
        """Panel Foundry даёт плагинам TesmioLoader доступ к интерфейсу игры. С библиотекой можно добавлять кнопки в панели зданий и пункты главного меню, рисовать страницы меню и перехватывать вызовы интерфейса. В репозитории есть карта интерфейса, утилита для поиска вызовов в вашей версии игры и привязки для C, C++, Rust и Python.

В открытой республике нажмите Ctrl+Shift+I и наведите курсор на элемент интерфейса. Инспектор покажет адреса вызовов, которые удалось определить.""",
    ),
    Item(
        "republic-ledger", "The Republic Ledger", "wrsr_mod_browser.dll", "#d2ae7f", "The Republic\nLedger",
        """Open Mods, right below Workshop in the main menu. The left pane lists the TesmioLoader plugins running in this session. Select one to see its details, settings and files. If the plugin allows edits, you can change its settings here.""",
        """Откройте пункт Mods сразу после «Мастерской» в главном меню. Слева показаны плагины TesmioLoader, которые запущены в этой сессии. Выберите плагин, чтобы посмотреть сведения о нём, настройки и файлы. Здесь же можно менять настройки, которые плагин разрешает редактировать.""",
    ),
    Item(
        "housing-exchange", "Housing Exchange", "resident_relocation.dll", "#8fb69d", "Housing\nExchange",
        """Open the residence you want people to move into. Use one of the two move-in buttons to choose a source building or move people from randomly selected residences. When choosing a building, hover over it to see how many people would move and how many flats they would use. Families move together.

Each action moves up to 10 people by default. To change the limit, open Mods, select Housing Exchange and go to Settings in The Republic Ledger.""",
        """Откройте жилой дом, в который нужно переселить людей. Одна кнопка позволяет выбрать дом, из которого они переедут, другая переселяет людей из случайных домов. При выборе дома наведите на него курсор, чтобы узнать, сколько жителей переедет и сколько квартир они займут. Семьи переезжают вместе.

По умолчанию за раз переезжает до 10 человек. Если установлен The Republic Ledger, лимит можно изменить в меню Mods, в разделе Settings плагина Housing Exchange.""",
    ),
)


def link(url, label):
    return f"[url={url}]{label}[/url]"


def description(item, item_ids, language):
    russian = language == "russian"
    links = [link(SOURCE_URL, "Исходный код на GitHub" if russian else "Source code on GitHub"),
             link(WORKSHOP_PAGE + LOADER_ID, "TesmioLoader")]
    if item.slug != "panel-foundry":
        panel_id = item_ids.get("panel-foundry")
        panel = link(WORKSHOP_PAGE + panel_id, "Panel Foundry") if panel_id else "Panel Foundry"
        links.append(("Требуется " if russian else "Requires ") + panel)
    if item.slug == "housing-exchange" and "republic-ledger" in item_ids:
        ledger = link(WORKSHOP_PAGE + item_ids["republic-ledger"], "The Republic Ledger")
        links.append(("Настройка лимита: " if russian else "Edit the move limit with ") + ledger)
    body = item.russian if russian else item.english
    return "\n\n".join([body, REQUIREMENTS[language], "\n".join(links)]) + "\n"


def preview(path, item, font_path):
    scale = PREVIEW_SIZE / 640
    poster = Image.new("RGB", (PREVIEW_SIZE, PREVIEW_SIZE), "#252c2c")
    draw = ImageDraw.Draw(poster)

    def px(*coords):
        return tuple(round(coord * scale) for coord in coords)

    def line(coords, width=3):
        draw.line(px(*coords), fill=item.accent, width=round(width * scale), joint="curve")

    def outline(coords, width=3):
        draw.rectangle(px(*coords), outline=item.accent, width=round(width * scale))

    headline = ImageFont.truetype(font_path, round(61 * scale))
    caption = ImageFont.truetype(font_path, round(22 * scale))
    outline((27, 27, 612, 612), 2)
    draw.rectangle(px(27, 27, 612, 39), fill=item.accent)
    draw.text(px(64, 77), "WORKERS & RESOURCES MODS", font=caption, fill=item.accent)
    draw.multiline_text(px(62, 151), item.cover, font=headline, fill="#f6ede0", spacing=0)

    if item.slug == "panel-foundry":
        outline((67, 367, 238, 489))
        line((67, 397, 238, 397))
        line((102, 420, 85, 442, 102, 464))
        line((201, 420, 218, 442, 201, 464))
        line((176, 419, 129, 464))
    elif item.slug == "republic-ledger":
        outline((67, 367, 238, 489))
        line((67, 397, 238, 397))
        line((120, 397, 120, 489))
        for y in (420, 439, 458):
            line((82, y, 106, y))
            line((135, y, 217 if y == 420 else 195, y))
    else:
        line((122, 416, 185, 370, 247, 416), 5)
        line((137, 407, 137, 482, 232, 482, 232, 407), 5)
        line((96, 447, 184, 447), 6)
        line((165, 427, 184, 447, 165, 467), 6)

    draw.text(px(64, 546), "Native GUI library" if item.slug == "panel-foundry" else "Uses Panel Foundry",
              font=caption, fill=item.accent)
    poster.save(path, optimize=True)


def vdf_value(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def sources(path, output):
    entries = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"], cwd=ROOT
    )
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in sorted(set(entries.decode().split("\0")) - {""}):
            file = ROOT / name
            if file.is_file() and not file.is_symlink() and not file.is_relative_to(output):
                archive.write(file, f"panel-foundry/{name}")


def stage_item(item, root, source, font_path, item_ids):
    output = root / item.slug
    content = output / "content"
    plugins = content / "tesmioloader/plugins"
    plugins.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(ROOT / "build" / item.dll, plugins / item.dll)
    if item.slug == "housing-exchange":
        icons = plugins / "editor"
        icons.mkdir(exist_ok=True)
        for icon in ("relocation_in_specific.png", "relocation_in_random.png"):
            shutil.copyfile(ROOT / "assets" / icon, icons / icon)
    shutil.copyfile(ROOT / "LICENSE", content / "LICENSE.txt")
    shutil.copyfile(source, content / "source.zip")
    russian = description(item, item_ids, "russian")
    body = description(item, item_ids, "english") + "\n[h2]Описание на русском[/h2]\n" + russian
    (content / "README.txt").write_text(
        f"{item.title}\n\n{item.english}\n\n{REQUIREMENTS['english']}\n\nSource: {SOURCE_URL}\n", encoding="utf-8"
    )
    cover = output / "previewimage.png"
    preview(cover, item, font_path)
    (output / "description.txt").write_text(body, encoding="utf-8")
    (output / "description.ru.txt").write_text(russian, encoding="utf-8")
    properties = {
        "appid": "784150",
        "publishedfileid": item_ids.get(item.slug, "0"),
        "contentfolder": str(content),
        "previewfile": str(cover),
        "visibility": "2",
        "title": item.title,
        "description": body.strip(),
    }
    entries = "\n".join(f'    "{key}" {vdf_value(value)}' for key, value in properties.items())
    manifest = output / "workshop.vdf"
    manifest.write_text(f'"workshopitem"\n{{\n{entries}\n}}\n', encoding="utf-8")
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "build/workshop/items")
    parser.add_argument("--item-id", action="append", default=[], metavar="SLUG=ID")
    options = parser.parse_args()
    output = options.output.resolve()
    if output == ROOT or ROOT.is_relative_to(output):
        parser.error("output must be a separate staging directory")
    item_ids = {}
    for value in options.item_id:
        slug, _, item_id = value.partition("=")
        if slug not in {item.slug for item in ITEMS} or not item_id.isascii() or not item_id.isdecimal() or int(item_id) < 1:
            parser.error(f"invalid --item-id {value!r}")
        item_ids[slug] = item_id
    for item in ITEMS:
        if not (ROOT / "build" / item.dll).is_file():
            parser.error(f"missing build/{item.dll}. Run ./build.sh first.")
    font_path = subprocess.check_output(
        ["fc-match", "-f", "%{file}", "DejaVu Sans:style=Bold"], text=True
    ).strip()
    output.mkdir(parents=True, exist_ok=True)
    source = output / "source.zip"
    sources(source, output)
    for item in ITEMS:
        print(stage_item(item, output, source, font_path, item_ids))


if __name__ == "__main__":
    main()
