"""Host tests for the same OBEX code used in the Kindle executable."""
import io
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
SRC = HERE.parent / "source"
FORMATS = (HERE / "formats.txt").read_bytes()
TEMP = tempfile.TemporaryDirectory()
BUILD = Path(TEMP.name)
EXE = BUILD / ("test.exe" if os.name == "nt" else "test")
cmd = [os.getenv("CC","gcc"), "-O2", "-I", SRC, "-I", SRC/"miniz",
       "-DMINIZ_NO_DEFLATE_APIS", "-DMINIZ_NO_ZLIB_COMPATIBLE_NAMES",
       HERE/"receiver.c", *(SRC/"miniz"/f for f in ("miniz.c","miniz_zip.c","miniz_tinfl.c"))]
if os.name == "nt":
    subprocess.run(["windres","test.rc",BUILD/"test.o"],cwd=HERE,check=True)
    cmd.append(BUILD/"test.o")
subprocess.run(cmd+["-o",EXE],check=True)

def packet(tag,body):
    return struct.pack(">BH",tag,len(body)+3)+body

def send(name, data, expected, existing=None, length=True, extra=0):
    with tempfile.TemporaryDirectory(dir=BUILD) as d:
        path=Path(d)
        (path/"formats.txt").write_bytes(FORMATS)
        if existing:
            (path/existing).write_bytes(b"old")
        with tempfile.TemporaryFile(dir=BUILD) as stream:
            stream.write(packet(128,b"\x10\0\x40\0"))
            head=packet(1,(name+"\0").encode("utf-16be"))
            if length:
                head+=struct.pack(">BI",195,len(data)+extra)
            stream.write(packet(2,head))
            for i in range(0,max(1,len(data)),16000):
                last=i+16000>=len(data)
                stream.write(packet(130 if last else 2,packet(73 if last else 72,data[i:i+16000])))
            stream.seek(0)
            r=subprocess.run([EXE],cwd=d,stdin=stream,capture_output=True)
        assert r.returncode==int(expected is None),(name,r.stderr)
        if existing:
            assert (path/existing).read_bytes()==b"old"
        if expected:
            assert (path/expected).read_bytes()==data, (expected,list(path.iterdir()))
        assert not list(path.glob("*.part"))
        assert len(list(path.iterdir()))==1+bool(existing)+bool(expected)

b=io.BytesIO()
with zipfile.ZipFile(b,"w",compression=zipfile.ZIP_DEFLATED) as z:
    z.writestr("META-INF/container.xml","<container/>")
    z.writestr("mimetype","application/epub+zip")
    z.writestr("content.opf","<package/>")
    z.comment=b"test"
for ext in FORMATS.decode().splitlines():
    name="Книга №1 📚."+ext.upper()
    send(name,b.getvalue() if ext.startswith("epub") else b"test"*9000,name)
send("Книга.fb2.zip",b"new","Книга (1).fb2.zip","Книга.fb2.zip")
send("file.txt",b"abc","file.txt",length=False)
send("a?.pdf",b"abc","a_.pdf")
send("empty.txt",b"","empty.txt")
send("large.pdf",b"x"*(65*1024*1024+1),"large.pdf")
send("short.pdf",b"x",None,extra=1)
send("short.pdf",b"x",None,extra=0xfffffffe)
send("broken.epub",b.getvalue()[:-15],None)
for name in ["../a.pdf","a\\b.txt","bad\0.exe.txt","foo.bat","bad","bad.epub.exe"]:
    send(name,b"x",None)
print("PASS: 62 extensions, UTF-16, collision, empty and unknown length, >64 MiB, truncation, invalid names")
