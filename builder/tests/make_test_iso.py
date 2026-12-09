"""Fabrique une image GDFX de test (creuse) : partition à l'offset XGD2, quelques fichiers et
default.xex, arbre binaire avec sous-arbres gauche et droit, et un sous-dossier."""
import struct, sys
xex_path, out, base = sys.argv[1], sys.argv[2], int(sys.argv[3], 0)
SECTOR = 2048
files = [("video", None), ("AvatarAssetPack", b"A" * 3000), ("default.xex", open(xex_path, "rb").read()),
         ("nxeart", b"N" * 100), ("x360_000.nfs", b"Z" * 5000)]
def entry(name, sector, size, attr, left=0, right=0):
    e = struct.pack("<HHIIBB", left, right, sector, size, attr, len(name)) + name.encode()
    return e + b"\xff" * ((-len(e)) % 4)
# placer les données
next_sector = 40
placed = []
for name, data in files:
    if data is None:
        placed.append((name, 0, 0, 0x10)); continue
    placed.append((name, next_sector, len(data), 0x80))
    next_sector += (len(data) + SECTOR - 1) // SECTOR
# arbre : racine = default.xex, gauche = AvatarAssetPack -> (gauche video), droite = nxeart -> (droite x360)
order = ["default.xex", "AvatarAssetPack", "video", "nxeart", "x360_000.nfs"]
info = {p[0]: p for p in placed}
sizes = [len(entry(n, 0, 0, 0)) for n in order]
offs = [sum(sizes[:i]) // 4 for i in range(len(order))]
links = {"default.xex": ("AvatarAssetPack", "nxeart"), "AvatarAssetPack": ("video", None), "nxeart": (None, "x360_000.nfs")}
blob = b""
for n in order:
    l, r = links.get(n, (None, None))
    _, s, sz, a = info[n]
    blob += entry(n, s, sz, a, offs[order.index(l)] if l else 0, offs[order.index(r)] if r else 0)
blob += b"\xff" * ((-len(blob)) % SECTOR)
with open(out, "wb") as f:
    vd = b"MICROSOFT*XBOX*MEDIA" + struct.pack("<II", 33, len(blob)) + b"\0" * 8
    vd += b"\0" * (0x7EC - len(vd)) + b"MICROSOFT*XBOX*MEDIA"
    vd += b"\0" * (SECTOR - len(vd))
    f.seek(base + 32 * SECTOR); f.write(vd)
    f.seek(base + 33 * SECTOR); f.write(blob)
    for name, s, sz, a in placed:
        data = dict(files)[name]
        if data: f.seek(base + s * SECTOR); f.write(data)
    f.truncate(base + next_sector * SECTOR + 7 * 1024 * 1024)
print("ok", out)
