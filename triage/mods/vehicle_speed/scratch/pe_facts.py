#!/usr/bin/env python3
"""Read-only PE facts for the vehicle-speed foundations slice (B-2xx).
Usage: python3 -I pe_facts.py <exe> [<other_exe_to_diff>]
Prints to stdout only; writes nothing."""
import sys, hashlib, pefile

path = sys.argv[1]
pe = pefile.PE(path, fast_load=False)
oh, fh = pe.OPTIONAL_HEADER, pe.FILE_HEADER
print("file", path)
print("TimeDateStamp 0x%08X" % fh.TimeDateStamp)
print("Machine 0x%X Characteristics 0x%04X" % (fh.Machine, fh.Characteristics))
print("ImageBase 0x%X SizeOfImage 0x%X SizeOfHeaders 0x%X CheckSum 0x%08X" % (
    oh.ImageBase, oh.SizeOfImage, oh.SizeOfHeaders, oh.CheckSum))
print("AddressOfEntryPoint 0x%X Subsystem %d" % (oh.AddressOfEntryPoint, oh.Subsystem))
print("DllCharacteristics 0x%04X" % oh.DllCharacteristics)
for flag, name in [(0x20, "HIGH_ENTROPY_VA"), (0x40, "DYNAMIC_BASE"), (0x80, "FORCE_INTEGRITY"),
                   (0x100, "NX_COMPAT"), (0x200, "NO_ISOLATION"), (0x400, "NO_SEH"),
                   (0x1000, "APPCONTAINER"), (0x4000, "GUARD_CF"), (0x8000, "TERMINAL_SERVER_AWARE")]:
    print("  %-22s %s" % (name, bool(oh.DllCharacteristics & flag)))
print("RELOCS_STRIPPED", bool(fh.Characteristics & 1))
print("-- data directories")
for i, d in enumerate(oh.DATA_DIRECTORY):
    if d.Size:
        print("  %2d %-40s rva 0x%08X size 0x%X" % (i, d.name, d.VirtualAddress, d.Size))
print("-- sections")
for s in pe.sections:
    c = s.Characteristics
    prot = ("R" if c & 0x40000000 else "-") + ("W" if c & 0x80000000 else "-") + ("X" if c & 0x20000000 else "-")
    print("  %-10s va 0x%09X vsz 0x%09X raw 0x%09X rsz 0x%09X %s char 0x%08X" % (
        s.Name.rstrip(b"\0").decode(errors="replace"), oh.ImageBase + s.VirtualAddress, s.Misc_VirtualSize,
        s.PointerToRawData, s.SizeOfRawData, prot, c))
print("-- imports")
for e in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
    print("  %-50s %d" % (e.dll.decode(), len(e.imports)))
for e in getattr(pe, "DIRECTORY_ENTRY_DELAY_IMPORT", []):
    print("  delay %-44s %d" % (e.dll.decode(), len(e.imports)))
print("-- exports", len(pe.DIRECTORY_ENTRY_EXPORT.symbols) if hasattr(pe, "DIRECTORY_ENTRY_EXPORT") else 0)
if hasattr(pe, "DIRECTORY_ENTRY_TLS"):
    t = pe.DIRECTORY_ENTRY_TLS.struct
    print("-- TLS AddressOfCallBacks 0x%X StartRaw 0x%X EndRaw 0x%X Index 0x%X" % (
        t.AddressOfCallBacks, t.StartAddressOfRawData, t.EndAddressOfRawData, t.AddressOfIndex))
    cbs = []
    if t.AddressOfCallBacks:
        rva = t.AddressOfCallBacks - oh.ImageBase
        while True:
            v = pe.get_qword_at_rva(rva)
            if not v:
                break
            cbs.append(v); rva += 8
    print("   callbacks", [hex(x) for x in cbs])
if hasattr(pe, "DIRECTORY_ENTRY_LOAD_CONFIG"):
    lc = pe.DIRECTORY_ENTRY_LOAD_CONFIG.struct
    print("-- load config")
    for k in ["Size", "SecurityCookie", "GuardCFCheckFunctionPointer", "GuardCFDispatchFunctionPointer",
              "GuardCFFunctionTable", "GuardCFFunctionCount", "GuardFlags", "GuardLongJumpTargetTable",
              "GuardLongJumpTargetCount", "GuardEHContinuationTable", "GuardEHContinuationCount",
              "GuardXFGCheckFunctionPointer", "GuardXFGDispatchFunctionPointer", "DynamicValueRelocTable",
              "CHPEMetadataPointer", "VolatileMetadataPointer"]:
        if hasattr(lc, k):
            print("   %-34s 0x%X" % (k, getattr(lc, k)))
    for k in ["GuardCFCheckFunctionPointer", "GuardCFDispatchFunctionPointer"]:
        v = getattr(lc, k, 0)
        if v:
            print("   *%s = 0x%X" % (k, pe.get_qword_at_rva(v - oh.ImageBase)))
if hasattr(pe, "DIRECTORY_ENTRY_BASERELOC"):
    n = sum(len(b.entries) for b in pe.DIRECTORY_ENTRY_BASERELOC)
    print("-- base relocs blocks %d entries %d" % (len(pe.DIRECTORY_ENTRY_BASERELOC), n))
else:
    print("-- base relocs: none")
if hasattr(pe, "DIRECTORY_ENTRY_DEBUG"):
    for d in pe.DIRECTORY_ENTRY_DEBUG:
        e = d.entry
        extra = ""
        if e is not None and hasattr(e, "PdbFileName"):
            g = e.Signature_String if hasattr(e, "Signature_String") else ""
            extra = "pdb=%s age=%s guid=%s" % (e.PdbFileName.rstrip(b"\0").decode(errors="replace"), e.Age, g)
        print("-- debug type %d ts 0x%08X %s" % (d.struct.Type, d.struct.TimeDateStamp, extra))

if len(sys.argv) > 2:
    other = open(sys.argv[2], "rb").read()
    me = open(path, "rb").read()
    print("-- diff vs", sys.argv[2], "len", len(me), len(other))
    runs, start, prev = [], None, None
    for i in range(min(len(me), len(other))):
        if me[i] != other[i]:
            if start is None:
                start = i
            elif i - prev > 16:
                runs.append((start, prev)); start = i
            prev = i
    if start is not None:
        runs.append((start, prev))
    for a, b in runs:
        try:
            rva = pe.get_rva_from_offset(a)
            va = "0x%X" % (oh.ImageBase + rva) if rva is not None else "hdr"
        except Exception:
            va = "hdr"
        print("  off 0x%X..0x%X (%d B) va %s  A=%s  B=%s" % (a, b, b - a + 1, va, me[a:b + 1].hex(), other[a:b + 1].hex()))
