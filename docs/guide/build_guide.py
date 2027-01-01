#!/usr/bin/env python3
"""Builds docs/Rclone-Explorer-Guide.pdf, the user guide.

    pip install reportlab pillow   # and the DejaVu fonts, see below
    python docs/guide/build_guide.py

The version comes from VERSION, the screenshots from docs/*.png (see
tools/screenshots/), and the remote icon tables from docs/remote-icons.md,
so a release only needs the text below checked. Text markup: **bold**,
*italic* and `code`; everything else is escaped.
"""
import html
import os
import re
import sys

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (CondPageBreak, Flowable, Image, KeepTogether,
                                PageBreak, Paragraph, SimpleDocTemplate,
                                Spacer, Table, TableStyle)

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DOCS = os.path.join(ROOT, "docs")
OUT = os.path.join(DOCS, "Rclone-Explorer-Guide.pdf")
VERSION = open(os.path.join(ROOT, "VERSION"), encoding="utf-8").read().strip()

# ---------------------------------------------------------------- fonts ----
# A font with arrows and ellipses (→ … ⋯): DejaVu (fonts-dejavu-core, and
# fonts-dejavu-extra for the italics).
FONT_DIRS = ["/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/dejavu",
             "/usr/share/fonts/TTF", os.path.expanduser("~/.fonts")]


def find_font(*names):
    """The first of these files found; the italics may be missing."""
    for name in names:
        for d in FONT_DIRS:
            p = os.path.join(d, name)
            if os.path.exists(p):
                return p
    sys.exit(f"{names[0]} not found: install the DejaVu fonts (fonts-dejavu-core)")


for alias, files in [("Sans", ["DejaVuSans.ttf"]), ("Sans-Bold", ["DejaVuSans-Bold.ttf"]),
                     ("Sans-Oblique", ["DejaVuSans-Oblique.ttf", "DejaVuSans.ttf"]),
                     ("Sans-BoldOblique", ["DejaVuSans-BoldOblique.ttf", "DejaVuSans-Bold.ttf"]),
                     ("Mono", ["DejaVuSansMono.ttf"])]:
    pdfmetrics.registerFont(TTFont(alias, find_font(*files)))
pdfmetrics.registerFontFamily("Sans", normal="Sans", bold="Sans-Bold",
                              italic="Sans-Oblique", boldItalic="Sans-BoldOblique")

# --------------------------------------------------------------- styles ----
GOLD = colors.HexColor("#F5B70A")      # the app's accent
AMBER = colors.HexColor("#A15C07")     # accent text on light backgrounds
INK = colors.HexColor("#1F2328")
GREY = colors.HexColor("#5E6B78")
RULE = colors.HexColor("#E3E6EA")
SOFT = colors.HexColor("#FFF7E0")

BODY = ParagraphStyle("body", fontName="Sans", fontSize=9.6, leading=14.2,
                      textColor=INK, spaceAfter=5)
BULLET = ParagraphStyle("bullet", parent=BODY, leftIndent=12, bulletIndent=2,
                        bulletFontName="Sans", spaceAfter=3)
H1 = ParagraphStyle("h1", fontName="Sans-Bold", fontSize=21, leading=26,
                    textColor=INK, spaceAfter=10)
KICKER = ParagraphStyle("kicker", fontName="Sans-Bold", fontSize=8.5, leading=11,
                        textColor=AMBER, spaceAfter=2)
H2 = ParagraphStyle("h2", fontName="Sans-Bold", fontSize=12.5, leading=16,
                    textColor=INK, spaceBefore=8, spaceAfter=4)
CAPTION = ParagraphStyle("caption", parent=BODY, fontSize=8.4, leading=11,
                         textColor=GREY, alignment=TA_CENTER, spaceAfter=10)
CELL = ParagraphStyle("cell", parent=BODY, fontSize=8.8, leading=12, spaceAfter=0)
CELL_B = ParagraphStyle("cellb", parent=CELL, fontName="Sans-Bold")
NOTE = ParagraphStyle("note", parent=BODY, fontSize=9.2, leading=13.4, spaceAfter=0)
TOC = ParagraphStyle("toc", parent=BODY, fontSize=11, leading=19, spaceAfter=0)


def md(text):
    """**bold**, *italic*, `code`; everything else escaped for reportlab."""
    parts = re.split(r"(`[^`]+`)", text)
    out = []
    for p in parts:
        if p.startswith("`") and p.endswith("`") and len(p) > 1:
            out.append('<font name="Mono" size="8.6" color="#3B4148">%s</font>'
                       % html.escape(p[1:-1], quote=False))
            continue
        p = html.escape(p, quote=False)
        p = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", p)
        p = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])", r"<i>\1</i>", p)
        out.append(p)
    return "".join(out)


class Rule(Flowable):
    def __init__(self, width=36 * mm, color=GOLD, thickness=2.2):
        super().__init__()
        self.width, self.color, self.thickness = width, color, thickness

    def wrap(self, *_):
        return self.width, self.thickness + 6

    def draw(self):
        self.canv.setStrokeColor(self.color)
        self.canv.setLineWidth(self.thickness)
        self.canv.line(0, 3, self.width, 3)


# ------------------------------------------------------------- builders ----
story = []
chapters = []
FRAME_W = A4[0] - 2 * 20 * mm


class ChapterTitle(Paragraph):
    """A chapter heading; its page number goes into the contents."""


def chapter(title):
    chapters.append(title)
    # a new page for the first chapter; after that, only when the rest of the
    # page is too short for a heading and the first lines
    story.append(PageBreak() if len(chapters) == 1 else CondPageBreak(80 * mm))
    if len(chapters) > 1:
        story.append(Spacer(1, 10 * mm))
    story.append(Paragraph(f"CHAPTER {len(chapters)}", KICKER))
    story.append(ChapterTitle(md(title), H1))
    story.append(Rule())
    story.append(Spacer(1, 4))


def h2(title):
    story.append(CondPageBreak(30 * mm))
    story.append(Paragraph(md(title), H2))


def p(text):
    story.append(Paragraph(md(text), BODY))


def bullets(*items):
    for it in items:
        story.append(Paragraph(md(it), BULLET, bulletText="•"))
    story.append(Spacer(1, 3))


def steps(*items):
    for i, it in enumerate(items, 1):
        story.append(Paragraph(md(it), BULLET, bulletText=f"{i}."))
    story.append(Spacer(1, 3))


def table(header, rows, widths=(0.32, 0.68)):
    data = [[Paragraph(md(h), CELL_B) for h in header]]
    data += [[Paragraph(md(c), CELL) for c in r] for r in rows]
    t = Table(data, colWidths=[w * FRAME_W for w in widths], repeatRows=1)
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), SOFT),
        ("LINEBELOW", (0, 0), (-1, 0), 1, GOLD),
        ("LINEBELOW", (0, 1), (-1, -1), 0.4, RULE),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("TOPPADDING", (0, 0), (-1, -1), 4),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
        ("LEFTPADDING", (0, 0), (-1, -1), 5),
    ]))
    story.append(t)
    story.append(Spacer(1, 8))


def note(kind, text):
    t = Table([[Paragraph(f"<b>{kind}</b>&nbsp;&nbsp;" + md(text), NOTE)]],
              colWidths=[FRAME_W])
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), SOFT),
        ("LINEBEFORE", (0, 0), (0, -1), 2.5, GOLD),
        ("LEFTPADDING", (0, 0), (-1, -1), 9),
        ("TOPPADDING", (0, 0), (-1, -1), 6),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 7),
    ]))
    story.append(KeepTogether([Spacer(1, 2), t, Spacer(1, 8)]))


def shot(name, caption, width=1.0):
    path = os.path.join(DOCS, name)
    from PIL import Image as PILImage
    w, h = PILImage.open(path).size
    dw = FRAME_W * width
    img = Image(path, width=dw, height=dw * h / w)
    img.hAlign = "CENTER"
    story.append(KeepTogether([Spacer(1, 4), img, Spacer(1, 4),
                               Paragraph(md(caption), CAPTION)]))


def remote_icon_tables():
    """The tables of docs/remote-icons.md, one per section."""
    text = open(os.path.join(DOCS, "remote-icons.md"), encoding="utf-8").read()
    for section in re.split(r"^## ", text, flags=re.M)[1:]:
        title, _, body = section.partition("\n")
        rows = []
        for line in body.splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) == 3 and cells[0].startswith("`"):
                rows.append(cells)
        if rows:
            h2(title.strip())
            table(["File name", "Service", "Built-in tile"], rows, (0.27, 0.48, 0.25))


# ================================================================ text ====
# Title page
logo = Image(os.path.join(DOCS, "logo.png"), width=22 * mm, height=22 * mm)
logo.hAlign = "LEFT"
story += [Spacer(1, 18 * mm), logo, Spacer(1, 8),
          Paragraph("Rclone Explorer", ParagraphStyle(
              "t", parent=H1, fontSize=34, leading=40, spaceAfter=4)),
          Paragraph(f"User guide · version {VERSION}", ParagraphStyle(
              "s", parent=BODY, fontSize=13, leading=18, textColor=AMBER)),
          Rule(width=50 * mm),
          Paragraph(md("The rclone GUI for Windows, Linux and Mac: browse, transfer, "
                       "sync and mirror all your cloud storage. An improved fork of *Rclone Browser*."),
                    ParagraphStyle("lead", parent=BODY, fontSize=11, leading=16)),
          Spacer(1, 10 * mm)]
shot("browser.png", "Browsing a remote in dark mode: tabs, address bar, command bar, the Icons view and the details pane.")

# Contents are filled in after the chapters are known (see the end).
CONTENTS_AT = len(story)

chapter("Getting started")
p("Rclone Explorer gives rclone a full graphical interface. rclone is the command line tool that "
  "connects to more than 70 cloud storage services: Google Drive, OneDrive, Dropbox, pCloud, S3, "
  "SFTP and many more. rclone is included in the download, and your existing rclone remotes "
  "appear automatically.")
h2("Requirements")
bullets("Windows 10 (version 1809 or newer) or Windows 11, 64-bit; or a 64-bit Linux distribution "
        "from 2022 or newer, such as Ubuntu 22.04, Debian 12 or Fedora 36; or a Mac with macOS 14.4 or "
        "newer (Apple or Intel chip).",
        "About 150 MB of disk space for the app and the bundled rclone.",
        "Optional: WinFsp (winfsp.dev) on Windows or FUSE 3 on Linux to mount remotes as drives; "
        "a media player such as VLC or mpv to stream.")
h2("Installing on Windows")
p("The latest release on GitHub (*Releases* on the project page, or the *Download* button on the "
  "website) has two downloads for Windows. They are the same app; pick one.")
table(["Download", "What it does"], [
    [f"**Installer**: `RcloneExplorer-{VERSION}-windows-x64-setup.exe`",
     "Asks who it is for. *Only for me* (the default) needs no administrator rights and installs "
     "into `%LOCALAPPDATA%\\Programs\\Rclone Explorer`. *Anyone who uses this computer* installs "
     "into `C:\\Program Files\\Rclone Explorer` after an administrator prompt. It adds a Start menu "
     "entry and an uninstaller, which asks whether to also delete your settings, saved tasks and "
     "mirrors; your rclone remotes are always kept."],
    [f"**Portable**: `RcloneExplorer-{VERSION}-windows-x64-portable.zip`",
     "Right-click the zip, choose *Extract All* and pick any folder: Documents, `D:\\Tools` or a "
     "USB stick all work. Run `Rclone Explorer.exe`. Everything the app writes stays in that folder."],
    ["**Scoop**",
     "`scoop bucket add rclone-explorer https://github.com/Jackpison/RcloneExplorer`, then "
     "`scoop install rclone-explorer`. Update it with `scoop update rclone-explorer`."],
], (0.36, 0.64))
note("Tip", "To check that a download is genuine, compare its SHA-256 checksum with `SHA256SUMS.txt` "
     "on the release page. In PowerShell: `Get-FileHash <file>`.")
h2("Installing on Linux")
table(["System", "What to do"], [
    ["Ubuntu 22.04+, Debian 12+, Mint 21+", f"Download `RcloneExplorer-{VERSION}-x86_64.deb` and open it, or "
     "`sudo apt install ./RcloneExplorer-*-x86_64.deb`."],
    ["Fedora", f"Download `RcloneExplorer-{VERSION}-x86_64.rpm` and open it, or "
     "`sudo dnf install ./RcloneExplorer-*-x86_64.rpm`."],
    ["openSUSE Tumbleweed", "`sudo zypper install --allow-unsigned-rpm ./RcloneExplorer-*-x86_64.rpm`"],
    ["ARM (Raspberry Pi, ARM laptops)", "The same files, ending in `aarch64` instead of `x86_64`. They "
     "need Ubuntu 24.04, Debian 13 (also as Raspberry Pi OS), Fedora 40 or newer."],
    ["Others", "The AppImage, below."],
], (0.36, 0.64))
p("A new version is installed the same way, over the old one. Your settings are kept.")
steps(f"Download `RcloneExplorer-{VERSION}-x86_64.AppImage` from the latest release.",
      "Make it executable: `chmod +x RcloneExplorer-*.AppImage`, or in your file manager "
      "*Properties → Allow executing as program*.",
      "Run it.")
p("If the AppImage does not start, install FUSE 2 (`libfuse2t64` on Ubuntu 24.04 and newer, `libfuse2` on "
  "older releases) or start it with `--appimage-extract-and-run`.")
h2("Installing on a Mac")
steps(f"Open `RcloneExplorer-{VERSION}-macos-universal.dmg` and drag **Rclone Explorer** onto "
      "**Applications**.",
      "Open it from *Applications*. macOS says that it cannot check the app, because it is not "
      "registered with Apple. Click **Done**.",
      "Open *System Settings → Privacy & Security*, scroll down to *Rclone Explorer* and click "
      "**Open Anyway**. On macOS 14 you can also right-click the app and choose **Open**.")
p("This is needed once for each version. To update, download the new version, quit the app and drag "
  "the new one onto *Applications*. Your settings are kept.")
p("With Homebrew: `brew tap jackpison/rclone-explorer https://github.com/Jackpison/RcloneExplorer`, then "
  "`brew install --cask jackpison/rclone-explorer/rclone-explorer`. Update it with "
  "`brew upgrade --cask rclone-explorer`.")
h2("First start")
p("Your rclone remotes appear on the Home page and in the sidebar. If you have none yet, click "
  "**New remote** on the Home page, or **+** next to *Remotes* in the sidebar, pick your service "
  "and sign in (see *Adding, editing and removing remotes*). The new remote then appears in the "
  "app.")
h2("The Home page")
p("Each remote has a card showing how full it is. Over 90% full, the bar turns red and says "
  "**Almost full**. When a cloud's sign-in has run out (common with Google Drive and OneDrive), "
  "the card says **Sign-in expired**; click **Reconnect** to sign in again in your browser.")
bullets("Point at a card for three small buttons: **Open**, **Mirror** (a new mirror of that "
         "remote) and **Drive** (use it as a drive).",
         "**Drop files** from your file manager onto a card to upload them to the top of that "
         "remote. The card lights up while you drag.",
         "**Search all clouds** at the top finds files and folders by name on every remote, one "
         "after the other. Double-click a result to open its folder.",
         "**Pinned**: right-click a folder in a remote → **Pin to Home**. Click the pin to open the "
         "folder; right-click it to unpin.",
         "**Recent activity** lists the last few transfers and mirror runs; a failed transfer has "
         "**Retry**. **See all** opens the full history.",
         "**Next up** shows the next scheduled run and how your mirrors are.",
         "**Get started** shows only what you haven't used yet (sync a folder, use a cloud as a "
         "drive, schedule a task). **Hide** removes it; *Settings → Appearance* brings it back.",
         "While something runs, a slim bar at the bottom shows it, with a link to Transfers.")
note("Tip", "If rclone is missing, the app offers to download the latest official version for you. "
     "The download is checked against rclone's published checksum before it is used.")
h2("Coming from Rclone Browser")
p("Rclone Explorer is an improved fork of Rclone Browser, so settings and saved tasks carry over. On "
  "Linux and in a non-portable Windows setup there is nothing to do. For a portable Windows setup, "
  "copy your old `RcloneBrowser.ini` (or `RcloneExplorer.ini`) and `tasks.bin` next to "
  "`Rclone Explorer.exe`; they are picked up on the first start and the old file stays as a backup.")

chapter("The window at a glance")
shot("home.png", "The Home page: a card for each remote with its storage, pinned folders, recent activity and what runs next.")
table(["Area", "What it does"], [
    ["Sidebar: **Home**", "All remotes as cards, pinned folders, recent activity and what runs "
     "next. Double-click a card to browse it."],
    ["Sidebar: **Mirror**", "Folders kept identical on your other remotes (see *Mirror*)."],
    ["Sidebar: **Encryption**", "Folders on your clouds that only you can read (see *Encryption*). "
     "The number shows how many vaults are unlocked."],
    ["Sidebar: **Transfers**", "Running and finished copies, syncs, mounts and streams. The "
     "number shows how many are running."],
    ["Sidebar: **Saved tasks**", "Transfers you saved to run again, by hand or on a schedule."],
    ["Sidebar: **Remotes**", "Every remote with its logo. Click to open it; right-click for "
     "*Open in new tab*, *Close all tabs*, *Sign in again*, *Edit in rclone config*, *Remove* "
     "and *Reload remotes*. **+** adds a remote, the sort "
     "button orders the list."],
    ["Sun / moon button", "Next to the app name: switches between light and dark. The new theme "
     "spreads in a circle from the button."],
    ["Sidebar footer", "**Features** lists everything the app can do; click one to try it. "
     "Below it are **Settings** and **Help**: *Check for updates…*, the user guide, "
     "GitHub, About and Quit. A gold dot on Help means an update is ready; it is then listed "
     "first in the menu."],
    ["Status bar", "The app version and messages on the left, the rclone version on the right. "
     "When an rclone update is available, the rclone version becomes a link."],
])

chapter("Remotes")
p("A remote is one storage location set up in rclone: your Google Drive, a OneDrive account, an "
  "S3 bucket, an SFTP server and so on. Rclone Explorer reads them from rclone's configuration "
  "file, so every remote you made with rclone is there.")
h2("Adding, editing and removing remotes")
p("Click **New remote** (or **+** next to *Remotes*). The *Add a remote* window opens:")
bullets(
    "**Pick the service.** The common ones are tiles; type in the search box, or click "
    "*All services*, for the 70+ others your rclone knows.",
    "**Give it a name.** A free name is filled in; change it if you like.",
    "**Sign in.** For Google Drive, OneDrive, Dropbox and other services with a web sign-in, "
    "click *Sign in with browser*: the service's own page opens in your browser, you allow "
    "rclone access there, and the window carries on by itself. The app never sees your "
    "password. If the page did not open, use *Copy the sign-in link*. For servers such as SFTP, "
    "WebDAV or S3 storage, fill in the short form and click *Connect*; less common settings are "
    "under *More options*.",
    "**Questions from rclone.** When rclone needs to know something more (for example Google "
    "Drive's warning about its shared client ID), the question is shown in the window.",
    "**Done.** The app lists the new remote's top folder once to check that it works. If it "
    "does not, you see rclone's message and can go back to the settings or keep the remote "
    "anyway. A setup you cancel, or that fails, is removed again, so nothing half made stays "
    "behind.",
)
p("rclone does all of this itself, through a private helper that only listens on your computer, "
  "and keeps the remote in its own `rclone.conf`, exactly as `rclone config` would. **Set up in "
  "rclone config** on every page opens rclone's own questions in a terminal instead, with every "
  "option.")
p("Right-click a remote on the Home page or in the sidebar for **Sign in again…** (when its "
  "sign-in has expired; cancelling leaves the remote as it was), **Edit in rclone config** and "
  "**Remove…** (it only removes the remote from `rclone.conf`; the files stored there are not "
  "touched).")
h2("Logos and sorting")
p("Each remote shows the logo of its service, or a colour-coded tile for its storage type. Logos "
  "for 34 popular services are included, and you can add your own (see *Custom remote icons*). "
  "The sort button next to *Remotes* orders the list by configuration order, name or type; "
  "choose *Custom (drag to reorder)* to drag them into your own order.")
h2("A password-protected configuration")
p("If your rclone configuration is encrypted, the app asks for its password once per session. "
  "The password is kept only in memory and passed to rclone through an environment variable, "
  "never on a command line and never written to disk.")

chapter("Browsing files")
shot("details-light.png", "The Details view in light mode, with folder sizes in the Size column and a folder selected.")
h2("Tabs")
bullets("Clicking a remote in the sidebar opens it in a tab, or switches to it if it is open already.",
        "**Ctrl+T** or the **+** after the last tab opens the current remote in another tab, for "
        "example to work in two folders side by side.",
        "Close a tab with its **×**, **Ctrl+W** or a middle-click. Drag tabs to reorder them.")
h2("Icons and Details views")
p("The two buttons at the right of the command bar switch the view. **Details** (Ctrl+Shift+2), the "
  "view you start with, is a list of the current folder with name, size, modified date and type: "
  "click a column header to sort, right-click it to also show *Extension* and *Path*. **Icons** "
  "(Ctrl+Shift+1) shows large icons, and photos as small pictures of themselves; Ctrl + mouse "
  "wheel makes them bigger or smaller. In both, double-click a folder or press Enter to open it. The choice "
  "is remembered.")
p("A click on the arrow next to a folder in the Details view shows what is in it, without leaving "
  "the folder you are in, and you can select items in several folders at once. If you don't want "
  "the arrows, turn off **⋯ → Show → Arrows to unfold folders**.")
h2("The command bar")
p("With nothing selected, the bar offers **New folder**, **Upload** and **Mount**. Select something "
  "and it shows how many items are selected, with **Download**, **Upload** and **New folder** (into one "
  "selected folder), **Rename** (one item), **Move** and **Delete**; the **×** clears the selection. Everything else is under **⋯**, and the "
  "right-click menu offers the same.")
h2("The details pane")
p("The **ⓘ** button (Alt+P) shows or hides a pane on the right. With nothing selected it describes "
  "the current folder: **What's inside** shows how many photos, videos, documents and other files it "
  "holds, and **Storage** how full the remote is (when the service reports it). **Download**, "
  "**Mirror**, **Pin** and **Link** act on that folder, or on what you select. Select a photo to "
  "see a preview; any item shows its size, date and location, with a button to copy the location. "
  "**Calculate** counts a folder's size, and **Show** works out a file's checksum (MD5 or another the remote supports). With "
  "several items selected it shows their total size and **Download all**.")
h2("Photo previews")
p("Photos up to 25 MB are downloaded in the background to make their previews, only for the "
  "folder you are looking at, and kept in a private cache so the folder opens quickly next time. "
  "Turn them off with **⋯ → Photo previews**.")
h2("Quick look")
p("Select a photo or a text file and press the **space bar** (or right-click → **Preview**) to "
  "look at it in a window without saving it anywhere. Photos up to 25 MB are shown whole; text "
  "files show their first 256 KB. Press the space bar again, or **Close**, to go back. **Open** "
  "downloads it and opens it in its usual app. **Help → Keyboard shortcuts** lists every shortcut.")
h2("Folder sizes")
p("Turn on **⋯ → Show folder sizes** (or right-click the column headers in the Details view) and "
  "each folder's size is worked out in the background and shown in the Size column, with **…** "
  "while it is being counted. You can keep browsing meanwhile. On a cloud remote this reads every "
  "file inside, so a big folder can take a while.")
h2("Moving around, address bar and filter")
bullets("**Back** and **Forward** (Alt+Left, Alt+Right or the mouse's side buttons) go through the "
        "folders you visited; **Up** (Alt+Up or Backspace) goes to the parent folder.",
        "The address bar shows where you are; click any part to jump there. Click empty space in "
        "it, or press **Ctrl+L**, to type or paste a path such as `Photos/2024`. The copy button "
        "copies the path in rclone notation (`remote:path`).",
        "**Filter this folder** (Ctrl+F) hides the items whose names do not contain what you "
        "type. **Esc** clears it. To look in subfolders too, use **Search**.")
h2("When a folder cannot be listed")
p("If rclone cannot list a folder (you are offline, or a sign-in expired), the files that were "
  "shown stay, and a red strip says what went wrong. It clears when you move on.")
h2("Narrow windows")
p("When the window is narrow, the command bar shows icons only; hover over one to see its name. "
  "Google Drive remotes also have **Show files shared with me** in the **⋯** menu.")

chapter("Search")
shot("search-light.png", "Searching Google Drive for “img_202”: every match, with the folder it is in.", 0.82)
p("**Search** (the button next to the filter, or **Ctrl+Shift+F**) finds files and folders by "
  "name in the current folder and every folder inside it. Type part of a name and press Enter. "
  "Upper and lower case do not matter.")
bullets("Matches appear while the search runs, with their folder, size and date. Click a column "
        "header to sort them.",
        "**Show in folder** (or a double-click, or Enter) opens the folder that holds a match, "
        "with the match selected. The Search window stays open, so you can go through several.",
        "**Stop** ends a long search; what was found so far stays in the list.",
        "A search stops at 5,000 matches: type more of the name to find fewer.",
        "Hidden files are searched only when *Show hidden files and folders* is on in Preferences.")
p("Search lists every folder below the starting point, so on a big cloud remote it can take a "
  "while. Start it from the folder you need rather than the top of the remote when you can.")

chapter("Working with files")
p("Select one or more items, then use the command bar, the right-click menu or a shortcut.")
table(["Command", "What happens"], [
    ["**New folder** (F7)", "Creates a folder in this folder, or in the one you have selected."],
    ["**Upload** (Ctrl+U)", "Opens the transfer dialog to copy files from your computer to this folder, or into the one you have selected. You "
     "can also drag files and folders from your file manager onto the file list, or straight onto a folder in it."],
    ["**Download** (Ctrl+D)", "Opens the transfer dialog to copy the selection to your computer."],
    ["**Rename** (F2)", "Renames the selected file or folder."],
    ["**Move**", "Moves the selection to another folder on the same remote."],
    ["**Delete** (Del)", "Deletes the selection after you confirm. This cannot be undone."],
    ["**Mount**", "Makes the folder a drive (see *Mounting and streaming*)."],
    ["**Refresh** (F5)", "Reloads the current folder."],
    ["**Open** (Enter)", "Downloads a file to a private folder and opens it in its usual app. "
     "Programs and scripts are never opened, and files over 200 MB ask first."],
    ["⋯ **Make a copy**", "Puts a copy of the file in the same folder."],
    ["⋯ **Copy path**", "Copies the item's path in rclone notation."],
    ["⋯ **Open in new tab**", "Opens the folder in another tab."],
    ["⋯ **Mirror this folder…**", "Starts a new mirror with this folder as the source (see *Mirror*)."],
    ["⋯ **Stream**", "Plays a video or audio file in your player without downloading it first."],
    ["⋯ **Folder size**", "Counts the files and the total size of the selected folder."],
    ["⋯ **Folder tree**", "Shows the folder structure as text."],
    ["⋯ **Export file list**", "Saves a list of the files as text or CSV."],
    ["⋯ **Copy public link**", "Creates a sharing link, where the service supports it."],
    ["⋯ **Show folder sizes**", "Shows each folder's size in the Details view (see *Browsing files*)."],
    ["⋯ **Hidden files**, **Photo previews**", "Show or hide hidden files and photo previews."],
], (0.3, 0.7))
h2("Tools")
p("The **Tools** button next to *Search* (also in the right-click menu) works on the selected "
  "folder, or the folder you are in:")
table(["Tool", "What it does"], [
    ["**Compare with…**", "Compares this folder with another one (on any remote or on this "
     "PC) and lists the differences, without changing anything. *Compare sizes only* is faster."],
    ["**Copy to another remote…**", "Copies (or moves) this folder to a folder on another remote, "
     "picked with a folder browser."],
    ["**Two-way sync…**", "Keeps two folders in step in both directions (rclone bisync). The "
     "first run builds the starting point; try a dry run first."],
    ["**What takes up space…**", "Lists the biggest folders and files first, with how much of the "
     "whole each one is. Double-click a folder to look into it; *Show in folder* takes you there. "
     "It counts in the background and changes nothing."],
    ["**Download from a link…**", "Paste a web link: the file goes straight into this folder, "
     "without being saved on this computer first. It never replaces a file that is there. If the "
     "website gives no file name, the app asks for one."],
    ["**Remove duplicates…**", "Finds files with the same name in one folder (some services allow "
     "that) and keeps the newest, oldest, largest or smallest, or renames them. *Dry run* is on at first: "
     "it only shows what would happen."],
    ["**Empty trash / clean up…**", "Empties the remote's trash or removes old file versions, "
     "where the service supports it."],
], (0.3, 0.7))
h2("The transfer dialog")
p("Upload, Download and saved tasks share one dialog. **Mode** chooses *Copy* (keep the source), "
  "*Move* (delete the source afterwards) or *Sync* (make the destination identical, which can "
  "delete files there). *Skip files* and *Compare* control which files are transferred; the "
  "*Transfer* tab sets parallel transfers, retries and timeouts; *Exclude* takes rclone filter "
  "patterns such as `*.tmp`. **Run** starts the transfer, **Dry run** only shows what would "
  "happen, **Save task** keeps the settings for next time.")
p("With several files or folders selected, the same dialog works on all of them. The destination "
  "can also be another remote: type `remote:folder`. **Sync** then only deletes inside the "
  "folders you chose.")
note("Important", "Always try a **Dry run** before a **Sync**: sync deletes files on the "
     "destination that are not in the source.")

chapter("Transfers")
shot("transfers-dark.png", "Two running transfers with their statistics and per-file progress.")
bullets("The coloured pill shows the state: *Running* (gold), *Paused*, *Done* (green) or an "
        "error (red). Click it to show or hide the details.",
        "The header line shows progress, speed and time left, even when the card is collapsed.",
        "**Pause** and **Resume** freeze the transfer and continue it later. After a very long "
        "pause some services drop the connection; rclone then retries by itself.",
        "The copy button copies the matching rclone command line, handy for scripts.",
        "The **×** removes a finished transfer. On a running one it asks *Cancel this transfer?* "
        "first; *Keep running* or Esc leaves it alone.",
        "**Show Output** shows rclone's full log. Include it when you report a problem.",
        "A failed transfer has a **Retry** button: it runs the same transfer again in a new card.",
        "**History** (top right) lists finished transfers, also from earlier days, newest first. "
        "Point at one to see where it went from and to. **Clear history** empties the list; your "
        "files are not touched.")
h2("Speed limit")
p("**Settings → Transfers → Limit the speed** sets one limit for every transfer, mirrors and "
  "scheduled tasks included, so the rest of your network stays usable. Set the *Maximum speed*, "
  "and turn on *Only during these hours* to limit it only during the day, for example. Other "
  "rclone limits, such as `10M:2M`, can be typed under **Settings → Advanced**. A saved task "
  "with its own `--bwlimit` keeps it.")
h2("Encryption")
p("Files can be scrambled on your computer before they go to the cloud, so the service only "
  "ever stores encrypted data. The **Encryption** page offers two ways and lists all your "
  "encrypted folders. For rclone's own encryption click **New encrypted folder…** (or "
  "right-click a remote and choose **Set up encryption…**): pick a cloud, a folder on it, a name for the new encrypted remote and a password, and choose "
  "whether file and folder names are hidden too. This uses rclone's own crypt, so the files "
  "can also be opened with rclone on any computer.")
p("After that, the upload window has **Store as: Normal / Encrypted**. *Encrypted* sends the "
  "files through the new remote; the note next to it says where they go. The choice is "
  "remembered for each remote. To see the files as normal, open the encrypted remote, or "
  "right-click the original remote and choose **Open encrypted files**.")
p("Keep the password safe: without it nobody can open the files again. It is also stored in "
  "rclone.conf, so protect that file too (see *A password-protected configuration*).")
shot("encryption.png", "The Encryption page: two Cryptomator vaults and a folder encrypted by rclone.")
h2("Cryptomator vaults")
p("If you keep a Cryptomator vault on a cloud, click **Open a vault…** on the **Encryption** page. "
  "The first time, it "
  "shows what is needed step by step, such as downloading Cryptomator's own tool, which does the "
  "encryption. Then choose the vault's folder, type its password and "
  "choose a drive letter (on Linux, a folder; a Mac picks the place itself), and use the files as usual. While browsing, a "
  "line above the files says when a folder is a vault, with **Unlock vault…** next to it.")
p("No vault yet? Click **Create a vault…**, give it a name, choose a cloud and a password, and "
  "it is made and opened as a drive. Tick **Open it in File Explorer** if you want to see it there "
  "at once; otherwise click **Open** later. It always becomes a new folder; nothing that is already on "
  "the cloud is changed. Write the password down: a new vault has no recovery key until you let "
  "the free Cryptomator app show you one.")
p("Your vaults stay on that page, to unlock them again. An unlocked vault shows the number of "
  "files still uploading. **Lock** closes it and waits until everything has been uploaded. If you quit "
  "earlier, the rest stays encrypted on this computer and is uploaded the next time you unlock "
  "the vault.")
p("To add files without opening the vault first, choose it under **Store as** in the Upload window "
  "(it is chosen already when you upload from the vault's folder). The app asks for the password, "
  "copies the files in and locks the vault again. They need free space on this computer until they "
  "are uploaded. A saved task can't do this, because it would need the password.")
p("The same vault opens in Cryptomator's own phone and desktop apps. Press **Lock** here first, then "
  "choose *Add existing vault* there. It asks for the encrypted folder, the one with "
  "vault.cryptomator in it, not for the unlocked drive. On a computer you reach that folder through "
  "your cloud's sync app, or by mounting the cloud here.")
p("Your password is never saved. If you lose it and the recovery key, nobody can open the "
  "files, so keep both safe. On Windows this needs "
  "WinFsp, like mounting; the Flatpak version can't open vaults.")
h2("Finishing up")
p("When a transfer finishes or fails, the app can show a desktop notification and play a sound, "
  "and it keeps the computer awake while transfers run. All three can be turned off in Settings "
  "(see *Notifications, sounds and sleep*).")

chapter("Saved tasks and schedules")
p("A task is a saved transfer: source, destination and all options. Use tasks for jobs you "
  "repeat, such as a weekly backup.")
bullets("Create one with **Save task** in the transfer dialog, and give it a description.",
        "The **Saved tasks** page shows a card for each task: where it copies from and to, its schedule, "
        "and how the last run went, with the reason when it failed.",
        "Click **Run** to start it. **⋯**, or a right-click, has **Dry run**, **Edit…**, **Schedule…** "
        "and **Delete…**. Deleting asks first; it removes the task and its schedule, never your files.",
        "**Sort by** shows the tasks in the order they were saved, by name or by type "
        "(downloads first). Numbers sort naturally, so *Task 2* comes before *Task 10*.")
shot("tasks.png", "The Saved tasks page: how each task ran last, and which ones have a schedule.")
h2("Running a task on a schedule")
p("Choose **Schedule…** in the **⋯** menu of the task. Choose *Repeat every…* a number of minutes or hours, "
  "*Every day* at a time, or *On selected days* at a time. *Not scheduled* switches it off.")
note("Good to know", "Schedules run while Rclone Explorer is running, also when it is minimised "
     "to the system tray (turn on *Close to system tray* in Settings for that). A run "
     "missed while the app was closed is made up for once, about a minute after the next start "
     "(*Settings → General → Run missed schedules* turns that off). Turn on *Start when I log in* "
     "so the app is running after a restart too.")

chapter("Mirror")
p("A mirror keeps a folder, or any sub-folder, identical on your other remotes, each copy in a "
  "folder you choose: for example `Google Drive:Photos/Trips` → `pCloud:Backups/Trips` and "
  "`Koofr:Photos/Trips`. A folder on this PC works too, as the source (back up `D:\\Photos` to "
  "your clouds) or as a copy (an offline copy of a cloud folder on your computer).")
shot("mirror.png", "The Mirror page: a check of a work folder kept the same both ways with "
     "OneDrive. It lists what it would send, receive and move to the trash.")
h2("Making a mirror")
steps("Open **Mirror** in the sidebar and click **New mirror**. For a folder on your computer, "
      "you can also drag the folder from your file manager onto the Mirror page; the *Sync a "
      "folder* card on Home does the same.",
      "Choose the folder under **From** and the folder under **To**, each on this PC or on a "
      "cloud. Their sizes and file counts are shown.",
      "Choose **One way** (the second folder follows the first, and files that are only in the "
      "second go to a trash folder; you can add more destinations) or "
      "**Both ways** (a change on either side goes to the other).",
      "Choose what happens to removed and changed files: *Keep the old copy in a trash folder "
      "(safest)*, delete them, or, one way only, *Leave the destination alone (never remove)*.",
      "Optionally skip files by pattern (`*.tmp`, `Thumbs.db`…). Google Docs, Sheets and Slides "
      "are skipped unless you choose to copy them as Office files.",
      "Click **Save mirror**.")
shot("mirror-new-light.png", "The mirror window: a folder on this PC and one on OneDrive, set to Both ways.", 0.82)
p("One way, a file you delete in the first folder is removed from the second, and so is a file "
  "that exists only in the second. If a destination already holds files, the window says what "
  "will happen to them. Your home, Desktop and Documents folders themselves are refused as a "
  "destination; folders inside them are fine. One way can use the top level of a remote as its "
  "destination only with *Leave the destination alone*.")
h2("Both ways")
bullets("**Both ways** links exactly two folders, and can use a whole cloud (choose *Top level*).",
        "**The first sync** combines both folders and removes nothing. If a file differs, the "
        "newer one wins and the older one goes to the trash folder. A schedule starts after it.",
        "**Changed on both sides:** both versions are kept. The newer keeps its name, the other "
        "becomes for example `Budget.conflict1.xlsx`.",
        "**It stops instead of guessing** when more than half the files (and more than five) are missing on one side, "
        "or a folder is empty or gone (a drive that is not connected?). It says why; **Check** "
        "lists the files, and **Sync anyway…** goes ahead.",
        "**Google Docs, Sheets and Slides** are skipped unless you choose to copy them as Office "
        "files. Then a change to the Office file replaces the online document, which can lose "
        "formatting and comments.",
        "**Clouds that don't store file dates** (some WebDAV and FTP servers): an edit that "
        "leaves a file at exactly the same size isn't noticed. The card tells you when this "
        "applies.",
        "Don't let a second program, such as Syncthing or Google Drive for desktop, sync the same "
        "folder.")
h2("Check, then sync")
bullets("**Check** lists exactly what would be added, updated or removed on each side, without "
        "changing anything. **Apply these changes** then makes them.",
        "**Sync** goes straight ahead. **Sync all** syncs every mirror. Syncs run as normal "
        "transfers on the Transfers page.",
        "The chip on a mirror's card says *Manual*; click it to run the mirror on a schedule, with "
        "the same choices as for saved tasks.")
h2("Trash, history and problems")
bullets("Removed or replaced files go to `_SyncTrash/<date>/` on their side (for a folder on this "
        "PC, to a `_SyncTrash` folder next to it; on S3, B2 and similar storage, inside the "
        "same bucket). **⋯ → Clean up trash** deletes snapshots older "
        "than 7, 14, 30 or 90 days.",
        "**History** lists every check and sync with the files that changed.",
        "A sync into a folder that is another mirror's source asks first, so two mirrors cannot "
        "undo each other.")

chapter("Mounting and streaming")
h2("Mount a remote as a drive")
p("Select a folder and click **Mount**.")
bullets("**Windows:** install WinFsp from winfsp.dev first. Choose a free drive letter such as "
        "`Z:` and, optionally, the name File Explorer shows for it.",
        "**Linux:** install FUSE 3 (package `fuse3`) and choose an empty folder as the mount point.",
        "**Mac:** nothing extra is needed. Choose an empty folder as the mount point.",
        "**Cache:** *Writes (recommended)* suits most uses; *Full* is best for apps and media "
        "players; *Off* and *Minimal* use less disk but files cannot be edited in place. "
        "*Read-only* prevents changes.",
        "**Mount again when Rclone Explorer starts** (on by default): the drive comes back by "
        "itself the next time the app starts, also after a restart. The app first waits up to a "
        "minute for the network.")
p("The mount is listed under Transfers. To unmount, click its **×** and confirm; programs still "
  "using the drive lose access to its files, and it is no longer mounted again at start. "
  "Quitting the app also unmounts its drives, but those set to mount again come back next time. "
  "Default cache and drive options are set in **Settings → Drives**.")
h2("Stream media")
p("Set **Settings → General → Play videos and music with**, for example `\"C:\\Program Files\\VideoLAN\\VLC\\vlc.exe\" -` "
  "on Windows or `mpv -` on Linux, then use **⋯ → Stream** on a video or audio file. The stream "
  "is listed under Transfers; its **×** asks before stopping it.")

chapter("Notifications, sounds and sleep")
p("Three options in Settings, all on by default (the first two under **Notifications**, the "
  "last under **General**):")
table(["Option", "What it does"], [
    ["Tell me when transfers finish", "A message when a transfer finishes or fails, when a mirror "
     "check or sync finishes (once per run), and when a scheduled task starts. On Linux it uses "
     "the desktop's notification service, so it also shows without the tray icon. On Windows "
     "the tray icon appears for as long as the message."],
    ["Play a sound", "A short sound when a transfer finishes or fails."],
    ["Keep the computer awake", "Stops the computer from going to sleep while transfers run. "
     "The screen can still turn off."],
])
h2("Start and system tray")
p("*Always show in system tray* keeps an icon there; *Close to system tray* keeps the app (and "
  "its schedules) running when you close the window. Right-click the tray icon for *Show* and "
  "*Quit*.")
p("*Start when I log in, in the system tray* starts the app by itself when you log in, with only "
  "its tray icon showing (or minimised where there is no tray), so scheduled tasks, mirrors and "
  "remembered drives are ready. In the Flatpak your desktop is asked first. Starting the app "
  "while it already runs brings its window to the front.")

chapter("Settings")
p("Open **Settings** at the bottom of the sidebar. Pages are listed on the left; type in "
  "**Find a setting** (or press Ctrl+F) to jump straight to any option. Changes apply when you "
  "press **OK**; **Cancel** leaves everything as it was. The sun / moon button next to the app "
  "name switches between light and dark at once.")
table(["Page", "What it holds"], [
    ["General", "Start when I log in, the system tray, keeping the computer awake, the download "
     "and upload folders, and the player used by *Stream*."],
    ["Appearance", "Theme (Light, Dark or like the system), file and folder icons in five styles, striped rows, "
     "hidden files and photo thumbnails."],
    ["Transfers", "Files at once, a speed limit (optionally only during certain hours), what to "
     "do when a file already exists, comparing by checksum, and attempts. They are the starting "
     "point for uploads, downloads and the transfer window; a saved task's own options win, and "
     "mirrors always keep an exact copy."],
    ["Drives", "Default cache, read-only, and cache size and folder for mounted drives. Not in "
     "the Flatpak."],
    ["Notifications", "*Tell me when transfers finish* and *Play a sound*."],
    ["Updates", "The daily checks for Rclone Explorer and rclone (see *Updates*)."],
    ["Network", "A proxy for rclone. Restart the app after changing it."],
    ["Tasks & mirrors", "Where this copy keeps them, and importing them from another copy."],
    ["Advanced", "The rclone program and rclone.conf, and extra rclone options for every "
     "command, uploads, downloads and drives, for example `--fast-list`. Any rclone speed limit "
     "can be typed here too."],
])

chapter("Updates")
h2("Rclone Explorer")
bullets("Once a day the app asks GitHub whether there is a new version, and offers it: **Update "
        "now**, **Skip this version** or **Later**. Check by hand with **Help → Check for "
        "updates…**, which looks for a new Rclone Explorer and a new rclone at once and says "
        "so if both are up to date; switch the daily checks off in **Settings → Updates**.",
        "**Update now** downloads the new version, checks it against the release's published "
        "SHA-256 checksum, installs it and restarts. Your settings, saved tasks, mirrors, rclone "
        "and remotes are kept. The portable version swaps its files in place, and puts everything "
        "back if anything fails; the installed version runs the new setup.",
        "The app restarts to update, so it waits until running transfers, mounts and streams "
        "have finished or been stopped.",
        "A copy installed with Scoop points you to `scoop update rclone-explorer` instead. On "
        "Linux and Mac the release page opens; install the new version over the old one.")
h2("rclone")
bullets("Once a day the app asks downloads.rclone.org (GitHub as a fallback) for the newest rclone "
        "and offers it. **Help → Check for updates…** checks it by hand.",
        "Downloads come only over HTTPS, are checked against rclone's published SHA-256 "
        "checksums, and the new rclone must run and report the expected version before it "
        "replaces the old one.",
        "Running transfers and mounts finish with the previous rclone.")

chapter("Where things are stored")
h2("Windows, installed with the setup")
table(["What", "Where"], [
    ["The program", "`%LOCALAPPDATA%\\Programs\\Rclone Explorer` (for you) or "
     "`C:\\Program Files\\Rclone Explorer` (for all users)"],
    ["Settings", "The registry: `HKEY_CURRENT_USER\\Software\\rclone-browser`"],
    ["Saved tasks, mirrors, an updated rclone", "`%LOCALAPPDATA%\\rclone-browser\\rclone-browser`"],
    ["Your rclone configuration", "`%APPDATA%\\rclone\\rclone.conf`"],
])
h2("Windows, portable")
p("`Rclone Explorer.ini` next to the exe switches portable mode on. Everything the app writes "
  "stays in its folder, with paths relative to it, so the folder can be moved or copied to "
  "another PC.")
table(["What", "Where"], [
    ["rclone", "`rclone\\rclone.exe` (updated from inside the app)"],
    ["rclone configuration", "`%APPDATA%\\rclone\\rclone.conf` by default; copy it to "
     "`rclone\\rclone.conf` to take your remotes with you"],
    ["Settings / saved tasks", "`Rclone Explorer.ini` / `tasks.bin`"],
    ["Mirrors / their history", "`mirrors.json` / `mirror_history.json`"],
    ["Remote logos", "`icons\\remotes\\`"],
    ["Documentation", "`docs\\` (README, changelog, license, this guide)"],
])
p("**Settings → Tasks & mirrors** shows where this copy keeps its saved tasks and mirrors, with an "
  "**Open** button. A new portable folder starts without them; the app offers to bring them over "
  "from the installed copy or a portable folder next to it, and **Import from another copy…** "
  "takes them from any folder you choose, with their schedules. Tasks and mirrors already here "
  "are skipped, and the other copy keeps its own. If they cannot be saved (a read-only folder, a "
  "full disk), the app tells you.")
note("Security", "`rclone.conf` holds the access tokens for your cloud accounts. If you carry it "
     "on a USB stick, protect it with rclone's own encryption: run `rclone config`, choose `s` "
     "and set a configuration password.")
h2("Linux")
table(["What", "Where"], [
    ["Settings", "`~/.config/rclone-browser/rclone-browser.conf`"],
    ["Saved tasks, mirrors, an updated rclone, remote logos",
     "`~/.local/share/rclone-browser/rclone-browser/`"],
    ["Your rclone configuration", "`~/.config/rclone/rclone.conf`"],
    ["Portable AppImage", "Create a folder named like the AppImage plus `.config` next to it "
     "(for example `RcloneExplorer-<version>-x86_64.AppImage.config`); everything then stays "
     "beside the AppImage."],
])
h2("Mac")
table(["What", "Where"], [
    ["Settings", "`~/Library/Preferences/com.rclone-browser.rclone-browser.plist`"],
    ["Saved tasks, mirrors, an updated rclone, remote logos",
     "`~/Library/Application Support/rclone-browser/rclone-browser/`"],
    ["Your rclone configuration", "`~/.config/rclone/rclone.conf`"],
])
p("The folders are still called *rclone-browser* on purpose, so settings from Rclone Browser "
  "carry over.")

h2("Removing Rclone Explorer")
p("Your rclone remotes (`rclone.conf`) are never deleted by any of these; remove them first with "
  "right-click → **Remove…** on the Home page if you want. If *Start when I log in* is on, turn "
  "it off first in *Settings → General* (the Windows uninstaller removes it by itself).")
table(["Version", "How to remove it"], [
    ["Windows, installed", "*Settings → Apps → Installed apps → Rclone Explorer → Uninstall*. It asks "
     "whether to also delete your settings, saved tasks and mirrors."],
    ["Windows, portable", "Delete the folder. Everything the app wrote is in it."],
    ["Scoop", "`scoop uninstall rclone-explorer` keeps your settings, saved tasks and mirrors; "
     "`scoop uninstall --purge rclone-explorer` deletes them too."],
    ["Linux, .deb or .rpm", "`sudo apt remove rclone-explorer`, `sudo dnf remove rclone-explorer` or "
     "`sudo zypper remove rclone-explorer`. Your settings stay."],
    ["Linux, AppImage", "Delete the `.AppImage` file. To also delete your settings, saved tasks and "
     "mirrors, delete `~/.config/rclone-browser/` and `~/.local/share/rclone-browser/` (or the "
     "`.config` folder next to a portable AppImage)."],
    ["Mac", "Quit the app and move it from *Applications* to the Trash. Your settings stay."],
    ["Linux, Flatpak", "`flatpak uninstall io.github.jackpison.RcloneExplorer` keeps your settings; "
     "add `--delete-data` to delete them too."],
])

chapter("Custom remote icons")
p("To use your own picture for a storage type, put a file named after the type in the logo "
  "folder, then restart the app or right-click a remote and choose **Reload remotes**.")
bullets("**Windows:** `icons\\remotes` next to `Rclone Explorer.exe`.",
        "**Linux:** `~/.local/share/rclone-browser/rclone-browser/icons/remotes/`, or "
        "`icons/remotes/` next to the AppImage in portable mode.",
        "**Mac:** `~/Library/Application Support/rclone-browser/rclone-browser/icons/remotes/`.",
        "Use `<type>.png`, `.svg` or `.ico` (PNG wins if there are several): square, ideally SVG "
        "or a 256 × 256 px PNG with a transparent background.",
        "The icon applies to every remote of that type. The type is shown under each remote's "
        "name on the Home page.")
remote_icon_tables()

chapter("Keyboard shortcuts")
table(["Shortcut", "Action"], [
    ["Ctrl+T / Ctrl+W", "New tab / close tab (or middle-click the tab)"],
    ["Ctrl+F", "Filter the current folder (Esc clears)"],
    ["Ctrl+Shift+F", "Search this folder and its subfolders"],
    ["Ctrl+Shift+1 / Ctrl+Shift+2", "Icons view / Details view"],
    ["Ctrl + mouse wheel", "Bigger / smaller icons"],
    ["Enter, double-click", "Open a folder or file"],
    ["Alt+Left / Alt+Right", "Back / Forward (or the mouse's side buttons)"],
    ["Alt+Up, Backspace", "Parent folder"],
    ["Ctrl+L", "Type a path in the address bar"],
    ["Alt+P", "Show or hide the details pane"],
    ["F5", "Refresh"],
    ["F7", "New folder"],
    ["F2", "Rename"],
    ["Del", "Delete"],
    ["Ctrl+U / Ctrl+D", "Upload / Download"],
    ["Ctrl+Q", "Quit (asks first if transfers, mounts or streams are running)"],
], (0.35, 0.65))

chapter("Troubleshooting and FAQ")
h2("A folder shows a red strip, or a remote stays empty")
p("The strip shows rclone's message. An expired sign-in is renewed with "
  "`rclone config reconnect <remote>:` (or *New remote → e* to edit the remote).")
h2("A transfer fails")
p("Open its card on the Transfers page and click **Show Output** to see rclone's log. Include "
  "it when you report the problem.")
h2("Mounting does not work")
p("On Windows install WinFsp; on Linux install FUSE 3 and choose an empty folder. A Mac needs nothing extra.")
h2("The AppImage does not start")
p("Install FUSE 2, or run it with `--appimage-extract-and-run`. It needs a distribution from "
  "2022 or newer.")
h2("Windows SmartScreen blocks the app")
p("Click **More info**, then **Run anyway**. The checksums in `SHA256SUMS.txt` confirm that the "
  "file is the published one.")
h2("The portable 5.4.2 does not update itself")
p("The download was renamed in 5.4.4, so 5.4.2 cannot find it. Download the portable zip once "
  "by hand; later versions update themselves again.")
h2("Big folders load slowly")
p("Add `--fast-list` to *Default rclone options* for bucket storage (S3, B2, Google Cloud "
  "Storage). Some services are slow to list by nature.")
h2("Is it free? Does it collect data?")
p("It is free and open source (MIT license), with no account, no telemetry and no ads. It only "
  "connects to your own storage, and to GitHub and downloads.rclone.org for the update checks "
  "(see *Security and privacy*).")

chapter("Security and privacy")
bullets("Cloud credentials stay in rclone's own configuration; the app never stores them. A "
        "configuration password lives only in memory and reaches rclone through an environment "
        "variable, not a command line.",
        "Every download, of the app or of rclone, comes over HTTPS and is checked against its "
        "published SHA-256 checksum before it is used.",
        "rclone and media players are started without a shell, so file names cannot inject "
        "commands. Folder listings use rclone's JSON output, which handles any file name safely.",
        "**Open** never opens programs, scripts or shortcuts, and on Windows marks the downloaded "
        "copy as coming from the internet, so Windows and Office treat it with the usual care.",
        "Settings, saved tasks and mirrors are saved with a complete copy kept beside them until "
        "the save is done, so a crash or a full disk cannot lose them.",
        "The Windows build uses Control Flow Guard, CET shadow-stack compatibility, ASLR and DEP.",
        "Releases are built by GitHub Actions from the public source, with every build tool "
        "pinned to an exact version, and each release lists the SHA-256 of every download.")
h2("Network connections")
bullets("**Your storage:** rclone connects to the services and servers you set up, when you "
        "browse, transfer, mount, stream, sync or mirror, and when remembered drives are "
        "mounted again at start. The details pane asks the remote how full it is; photo "
        "previews download photos up to 25 MB from the folder you are looking at.",
        "**Rclone Explorer updates:** about once a day `api.github.com` is asked for the newest "
        "release; an update is downloaded from `github.com`.",
        "**rclone updates:** about once a day `downloads.rclone.org` is asked for the newest "
        "version; an update comes from there (or from GitHub as a fallback).",
        "Nothing about you or your files is sent. Both checks can be switched off in **Settings "
        "→ General → Updates**.")
p("To report a security problem privately, see `SECURITY.md` on the project page.")

chapter("For developers")
table(["Path", "Contents"], [
    ["`src/`", "C++20 / Qt 6 source. `main_window_shell.cpp` builds the sidebar and pages, "
     "`remote_widget.cpp` the browser, `mirror*.cpp` the Mirror feature, `theme.cpp` the "
     "colours, icons and style sheet."],
    ["`tests/`", "Unit tests (rclone output, commands, updates, mirrors, safe saving); run with "
     "`ctest`."],
    ["`docs/`", "Screenshots, `remote-icons.md` and this guide. The guide is built by "
     "`docs/guide/build_guide.py`, the screenshots by `tools/screenshots/demo.sh`."],
    ["`packaging/`", "Windows installer, Linux packages, Mac disk image, Flatpak, Scoop and winget."],
    ["`site/`", "The website, published by `.github/workflows/pages.yml`."],
    ["`.github/workflows/`", "Builds for Windows, Linux, Mac and the Flatpak on every push; a `v*` "
     "tag publishes a release."],
])
h2("Building")
bullets("Windows: Visual Studio 2022 or newer with C++ desktop tools, CMake 3.21+, Ninja and "
        "Qt 6.10+ for MSVC 64-bit (with Qt SVG).",
        "Linux: a C++20 compiler, CMake 3.21+, Ninja and Qt 6.10+ (with Qt SVG and Qt DBus).",
        "`cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`, then `cmake --build build` "
        "and `ctest --test-dir build`.")
h2("Releasing")
p("Set the new version in `VERSION`, add its section to `CHANGELOG.md`, retake the screenshots "
  "and rebuild this guide, push `main`, then push a tag such as `v" + VERSION + "`. The release "
  "workflow refuses a tag that does not match `VERSION`; it builds everything, publishes the "
  "release with its notes and checksums, and updates Scoop.")

# ------------------------------------------------------------ contents ----
# Built twice: the first run finds the page of each chapter (the contents
# fit on one page either way, so the numbers do not move).
pages = {}


def contents_flowables():
    rows = []
    for i, title in enumerate(chapters, 1):
        rows.append([Paragraph(f'<font color="#A15C07"><b>{i}</b></font>', TOC),
                     Paragraph(md(title), TOC),
                     Paragraph(str(pages.get(i, "")), ParagraphStyle(
                         "tocn", parent=TOC, alignment=2, textColor=GREY))])
    t = Table(rows, colWidths=[10 * mm, FRAME_W - 30 * mm, 20 * mm])
    t.setStyle(TableStyle([("LINEBELOW", (0, 0), (-1, -1), 0.4, RULE),
                           ("TOPPADDING", (0, 0), (-1, -1), 1),
                           ("BOTTOMPADDING", (0, 0), (-1, -1), 1),
                           ("LEFTPADDING", (0, 0), (-1, -1), 0)]))
    return [PageBreak(), Paragraph("Contents", H1), Rule(), Spacer(1, 6), t]


class Guide(SimpleDocTemplate):
    def afterFlowable(self, flowable):
        if isinstance(flowable, ChapterTitle):
            pages[len(pages) + 1] = self.page


def page(canvas, doc):
    if doc.page == 1:
        return
    canvas.saveState()
    canvas.setStrokeColor(RULE)
    canvas.setLineWidth(0.5)
    canvas.line(20 * mm, 14 * mm, A4[0] - 20 * mm, 14 * mm)
    canvas.setFont("Sans", 7.8)
    canvas.setFillColor(GREY)
    canvas.drawString(20 * mm, 9.5 * mm, f"Rclone Explorer {VERSION} · User guide")
    canvas.drawRightString(A4[0] - 20 * mm, 9.5 * mm, str(doc.page))
    canvas.restoreState()


doc = Guide(OUT, pagesize=A4, leftMargin=20 * mm, rightMargin=20 * mm,
                        topMargin=18 * mm, bottomMargin=20 * mm,
                        title=f"Rclone Explorer {VERSION} User Guide",
                        author="Rclone Explorer", subject="User guide",
                        creator="docs/guide/build_guide.py")
import copy
for run in range(2):
    found = dict(pages)          # the first run's page numbers, for the second
    body = copy.deepcopy(story)  # a build uses its flowables up
    pages.clear()
    pages.update(found)
    flow = body[:CONTENTS_AT] + contents_flowables() + body[CONTENTS_AT:]
    pages.clear()
    doc.build(flow, onFirstPage=page, onLaterPages=page)
print(f"{OUT}: version {VERSION}, {len(chapters)} chapters")
