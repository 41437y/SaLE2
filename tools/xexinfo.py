"""Lecture des en-têtes XEX2 (non chiffrés) : identité du titre, région, bibliothèques."""
import struct
import sys

KEYS = {
    0x000002FF: "RESOURCE_INFO",
    0x000003FF: "FILE_FORMAT_INFO",
    0x000005FF: "DELTA_PATCH_DESCRIPTOR",
    0x00000405: "BASE_REFERENCE",
    0x000080FF: "BOUNDING_PATH",
    0x00008105: "DEVICE_ID",
    0x00010001: "ORIGINAL_BASE_ADDRESS",
    0x00010100: "ENTRY_POINT",
    0x00010201: "IMAGE_BASE_ADDRESS",
    0x000103FF: "IMPORT_LIBRARIES",
    0x00018002: "CHECKSUM_TIMESTAMP",
    0x00018102: "ENABLED_FOR_CALLCAP",
    0x00018200: "ENABLED_FOR_FASTCAP",
    0x000183FF: "ORIGINAL_PE_NAME",
    0x000200FF: "STATIC_LIBRARIES",
    0x00020104: "TLS_INFO",
    0x00020200: "DEFAULT_STACK_SIZE",
    0x00020301: "DEFAULT_FILESYSTEM_CACHE_SIZE",
    0x00020401: "DEFAULT_HEAP_SIZE",
    0x00028002: "PAGE_HEAP_SIZE_AND_FLAGS",
    0x00030000: "SYSTEM_FLAGS",
    0x00040006: "EXECUTION_INFO",
    0x00040201: "TITLE_WORKSPACE_SIZE",
    0x00040310: "GAME_RATINGS",
    0x00040404: "LAN_KEY",
    0x000405FF: "XBOX360_LOGO",
    0x000406FF: "MULTIDISC_MEDIA_IDS",
    0x000407FF: "ALTERNATE_TITLE_IDS",
    0x00040801: "ADDITIONAL_TITLE_MEMORY",
    0x00E10402: "EXPORTS_BY_NAME",
}

REGIONS = [
    (0x000000FF, "NTSC/U (Amérique du Nord)"),
    (0x00000100, "NTSC/J Japon"),
    (0x00000200, "NTSC/J Chine"),
    (0x0000FC00, "NTSC/J reste de l'Asie"),
    (0x00010000, "PAL Australie/Nouvelle-Zélande"),
    (0x00FE0000, "PAL Europe (hors AU/NZ)"),
    (0xFF000000, "Autres"),
]


def u32(b, o):
    return struct.unpack_from(">I", b, o)[0]


def u16(b, o):
    return struct.unpack_from(">H", b, o)[0]


def main(path):
    b = open(path, "rb").read()
    if b[:4] != b"XEX2":
        sys.exit(f"Pas un XEX2 : {b[:4]!r}")
    module_flags, pe_off, _, sec_off, n = struct.unpack_from(">5I", b, 4)
    print(f"module_flags=0x{module_flags:08X} pe_data_offset=0x{pe_off:X} security_offset=0x{sec_off:X} headers={n}")
    hdr = {}
    for i in range(n):
        k, v = struct.unpack_from(">II", b, 0x18 + i * 8)
        hdr[k] = v
        print(f"  0x{k:08X} {KEYS.get(k, '?'):32s} 0x{v:08X}")

    def data(k):
        v = hdr[k]
        low = k & 0xFF
        if low in (0x00, 0x01):
            return None
        return v

    print()
    if 0x00040006 in hdr:
        o = hdr[0x00040006]
        media_id, version, base_version, title_id = struct.unpack_from(">4I", b, o)
        platform, exe_table, disc, ndisc = struct.unpack_from(">4B", b, o + 16)

        def ver(x):
            return f"{x >> 28}.{(x >> 24) & 0xF}.{(x >> 8) & 0xFFFF}.{x & 0xFF}"

        print(f"Title ID      : {title_id:08X}")
        print(f"Media ID      : {media_id:08X}")
        print(f"Version       : {ver(version)} (base {ver(base_version)})")
        print(f"Disque        : {disc}/{ndisc}")
    if 0x00010100 in hdr:
        print(f"Point d'entrée: 0x{hdr[0x00010100]:08X}")
    if 0x00010201 in hdr:
        print(f"Base image    : 0x{hdr[0x00010201]:08X}")
    if 0x000183FF in hdr:
        o = hdr[0x000183FF]
        sz = u32(b, o)
        print(f"Nom PE d'orig.: {b[o + 4:o + sz].split(b'\0')[0].decode(errors='replace')}")
    if 0x00040404 in hdr:
        print(f"Clé LAN       : présente ({b[hdr[0x00040404]:hdr[0x00040404] + 16].hex()})  -> System Link probable")
    else:
        print("Clé LAN       : absente")
    if 0x000003FF in hdr:
        o = hdr[0x000003FF]
        enc, comp = u16(b, o + 4), u16(b, o + 6)
        print(f"Format        : chiffrement={['aucun', 'normal'][enc] if enc < 2 else enc} compression={ {0: 'aucune', 1: 'basique', 2: 'LZX', 3: 'delta'}.get(comp, comp)}")

    # Sécurité : région, taille d'image, adresse de chargement
    s = sec_off
    image_size = u32(b, s + 4)
    image_flags = u32(b, s + 0x108 + 4)
    load_addr = u32(b, s + 0x110)
    region = u32(b, s + 0x178)
    allowed_media = u32(b, s + 0x17C)
    print(f"Adresse charg.: 0x{load_addr:08X}  taille image: 0x{image_size:X} ({image_size / 1048576:.1f} Mo)")
    regs = [name for mask, name in REGIONS if region & mask]
    print(f"Région        : 0x{region:08X} -> {', '.join(regs) if regs else 'aucune'}")
    print(f"Médias permis : 0x{allowed_media:08X}")

    if 0x000200FF in hdr:
        o = hdr[0x000200FF]
        sz = u32(b, o)
        cnt = (sz - 4) // 16
        print(f"\nBibliothèques statiques ({cnt}) :")
        for i in range(cnt):
            p = o + 4 + i * 16
            name = b[p:p + 8].split(b"\0")[0].decode()
            maj, mnr, bld, qfe = struct.unpack_from(">HHHH", b, p + 8)
            print(f"  {name:10s} {maj}.{mnr}.{bld}.{qfe & 0xFF}")

    if 0x000103FF in hdr:
        o = hdr[0x000103FF]
        size, strtab, nstr = struct.unpack_from(">3I", b, o)
        strs = [x.decode() for x in b[o + 12:o + 12 + strtab].split(b"\0") if x]
        print(f"\nBibliothèques importées ({nstr}) :")
        p = o + 12 + strtab
        end = o + size
        while p < end:
            lsize = u32(b, p)
            lib_id, lver, lmin = struct.unpack_from(">3I", b, p + 24)
            name_idx, count = struct.unpack_from(">HH", b, p + 36)
            nm = strs[name_idx] if name_idx < len(strs) else "?"
            print(f"  {nm:14s} v{lver >> 28}.{(lver >> 24) & 0xF}.{(lver >> 8) & 0xFFFF}  {count // 1} enregistrements d'import")
            p += lsize


if __name__ == "__main__":
    main(sys.argv[1])
