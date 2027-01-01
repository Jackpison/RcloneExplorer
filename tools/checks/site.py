#!/usr/bin/env python3
"""Checks the finished website in a folder (tools/checks/site.sh makes it):
links between its pages, their #targets, pictures, structured data, sitemap.
It first names each page's own scripts in its security policy: the browser
then runs those and no others."""
import base64
import hashlib
import json
import os
import re
import sys
import xml.etree.ElementTree as ET
from html.parser import HTMLParser

top = sys.argv[1]
home = "https://jackpison.github.io/RcloneExplorer/"
problems = []


class Page(HTMLParser):
    def __init__(self, text):
        super().__init__()
        self.ids, self.links, self.data, self.scripts, self.blocked = [], [], [], [], []
        self.into = None  # the list that the text of an open <script> goes to
        self.feed(text)

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        self.blocked += [k for k in a if k == "style" or k.startswith("on")]
        if a.get("id"):
            self.ids.append(a["id"])
        self.links += [a[k] for k in ("href", "src") if a.get(k)]
        if tag == "meta" and a.get("property") in ("og:image", "og:url"):
            self.links.append(a.get("content", ""))
        if tag == "script" and "src" not in a:
            self.into = self.data if a.get("type") == "application/ld+json" else self.scripts
            self.into.append("")

    def handle_endtag(self, tag):
        if tag == "script":
            self.into = None

    def handle_data(self, text):
        if self.into is not None:
            self.into[-1] += text


def read(name):
    with open(os.path.join(top, name), encoding="utf-8") as f:
        return f.read()


def file_of(address):
    """The file GitHub Pages sends for an address: "download" is download.html."""
    address = address or "index.html"
    return address if os.path.isfile(os.path.join(top, address)) else address + ".html"


def name_scripts(name, page):
    text = read(name)
    hashes = [base64.b64encode(hashlib.sha256(s.encode()).digest()).decode() for s in page.scripts]
    if "script-src 'self' __SCRIPTS__;" not in text:
        problems.append(f"{name}: no Content-Security-Policy")
    for attribute in page.blocked:
        problems.append(f"{name}: the policy blocks the attribute {attribute}=")
    with open(os.path.join(top, name), "w", encoding="utf-8", newline="") as f:
        f.write(text.replace("__SCRIPTS__", " ".join(f"'sha256-{h}'" for h in hashes)))


pages = {n: Page(read(n)) for n in sorted(os.listdir(top)) if n.endswith(".html")}
for name, page in pages.items():
    name_scripts(name, page)
    if "__" in re.sub(r"\w__\w", "", " ".join(page.data)):
        problems.append(f"{name}: a placeholder was not filled in")
    for i in {i for i in page.ids if page.ids.count(i) > 1}:
        problems.append(f"{name}: id {i} is there twice")
    for data in page.data:
        try:
            json.loads(data)
        except ValueError as e:
            problems.append(f"{name}: structured data: {e}")
    for link in page.links:
        if link.startswith(home):
            link = link[len(home):] or "index.html"
        if re.match(r"[a-z]+:", link):
            continue  # another site
        file, _, target = link.partition("#")
        if file.endswith(".html") and file != "index.html":
            problems.append(f"{name}: {link}: leave out .html")
        file = file_of(file.split("?")[0]) if file and file != "./" else file or name
        if not os.path.isfile(os.path.join(top, file)) and file != "./":
            problems.append(f"{name}: {link} does not exist")
        elif target and file in pages and target not in pages[file].ids:
            problems.append(f"{name}: {link}: there is no #{target}")
listed = [e.text for e in ET.fromstring(read("sitemap.xml")).iter() if e.tag.endswith("}loc")]
for url in listed:
    if not os.path.isfile(os.path.join(top, file_of(url[len(home):]))):
        problems.append(f"sitemap.xml: {url} does not exist")
for name in pages:
    if home + ("" if name == "index.html" else name[:-5]) not in listed:
        problems.append(f"sitemap.xml: {name} is missing")
print("\n".join(problems) or f"website: {len(pages)} pages are fine")
sys.exit(bool(problems))
