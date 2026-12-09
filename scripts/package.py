"""Build the end-user ZIP (dust-v1.0.0.zip) from this repository. Needs only Python 3.
   python3 -I scripts/package.py <output directory>"""
import hashlib, os, sys, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = sys.argv[1]
top = "dust-v1.0.0"
def read(p): return open(os.path.join(root, p), "rb").read()
readme = read("README.md").decode()
readme = readme[:readme.index("<!-- download -->")] + readme[readme.index("<!-- /download -->") + len("<!-- /download -->\n\n"):]   # the repository page only
a = readme.index("## More documentation"); b = readme.index("## License and credits")
readme = readme[:a] + "## More documentation\n\n[Installation](INSTALLATION.md) · [Control reference](docs/CONTROL_REFERENCE.md) · [Known limitations](KNOWN_LIMITATIONS.md) · [Release notes](RELEASE_NOTES.md) · [Third-party components](THIRD-PARTY.md). Source, build instructions and tests: the project's repository.\n\n" + readme[b:]
install = read("INSTALLATION.md").decode().replace("(from the unzipped folder, or `dist/` and `library/` in the repository)", "(from the unzipped folder)")
pack = read("dist/dust.pack")
files = {
    "dust.pack": pack,
    "README.md": readme.encode(),
    "INSTALLATION.md": install.encode(),
    "KNOWN_LIMITATIONS.md": read("KNOWN_LIMITATIONS.md"),
    "RELEASE_NOTES.md": read("RELEASE_NOTES.md"),
    "LICENSE": read("LICENSE"),
    "NOTICE.md": read("NOTICE.md"),
    "THIRD-PARTY.md": read("THIRD-PARTY.md"),
    "docs/CONTROL_REFERENCE.md": read("docs/CONTROL_REFERENCE.md"),
    "thumbs/dust.png": read("thumbs/dust.png"),
}
for name in ("page", "basement", "help"):
    files["docs/pictures/%s.png" % name] = read("docs/pictures/%s.png" % name)
sums = "".join("%s  %s\n" % (hashlib.sha256(files[n]).hexdigest(), n) for n in ["dust.pack"])
files["SHA256SUMS.txt"] = sums.encode()
os.makedirs(out, exist_ok=True)
path = os.path.join(out, top + ".zip")
with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
    for name in sorted(files):
        i = zipfile.ZipInfo(top + "/" + name, (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16
        z.writestr(i, files[name])
with open(os.path.join(out, "dust.pack"), "wb") as f:
    f.write(pack)
with open(os.path.join(out, "SHA256SUMS.txt"), "w") as f:              # the two files of the release
    for name in (top + ".zip", "dust.pack"):
        f.write("%s  %s\n" % (hashlib.sha256(open(os.path.join(out, name), "rb").read()).hexdigest(), name))
print(path)
