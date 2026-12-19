"""Bundle the offline web UI into one deterministic gzip resource at build time."""
import gzip
from pathlib import Path
import re


def bundle(folder, page="index.html"):
    html = (folder / page).read_text(encoding="utf-8")
    html = html.replace("<!-- network-panel -->", (folder / "wifi.html").read_text(encoding="utf-8"))

    def inline(match):
        name = match.group(1)
        tag = "style" if name.endswith(".css") else "script"
        return f"<{tag}>\n{(folder / name).read_text(encoding='utf-8')}\n</{tag}>"

    html = re.sub(r'<link rel="stylesheet" href="([\w.-]+)"\s*/?>', inline, html)
    html = re.sub(r'<script src="([\w.-]+)"></script>', inline, html)
    return gzip.compress(html.encode("utf-8"), compresslevel=9, mtime=0)


if __name__ == "__main__":
    import sys
    page = "setup.html" if "--setup" in sys.argv else "index.html"
    sys.stdout.buffer.write(bundle(Path(__file__).resolve().parents[1] / "web", page))
else:
    Import("env")
    # Keep workstation paths out of __FILE__ strings in public firmware.
    env.Append(CCFLAGS=[f"-ffile-prefix-map={Path.home()}=/build"])
    build = Path(env.subst("$BUILD_DIR")) / "generated"
    build.mkdir(parents=True, exist_ok=True)
    env.Append(CPPPATH=[str(build)])
    header = build / "portal_bundle.h"
    text = ""
    for name, page in (("webUI", "index.html"), ("setupUI", "setup.html")):
        data = bundle(Path(env.subst("$PROJECT_DIR")) / "web", page)
        text += "static const unsigned char " + name + "[] = {\n"
        text += "\n".join(",".join(map(str, data[i:i+32])) + "," for i in range(0, len(data), 32))
        text += "\n};\n"
    if not header.exists() or header.read_text() != text:
        header.write_text(text)
