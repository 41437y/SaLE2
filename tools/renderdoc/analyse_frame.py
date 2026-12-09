# dirt2 - Analyse d'une capture RenderDoc pour l'upscaling temporel (DLSS, FSR 3.1, XeSS).
#
# À lancer dans RenderDoc (qrenderdoc), capture ouverte :
#   Window > Python Shell > onglet « Run Scripts » > Open… (ce fichier) > Run
#
# Écrit à côté de la capture un rapport texte : les passes de rendu (cibles, profondeur, nombre de
# dessins), pour repérer la scène 3D, le tampon de profondeur et le début du HUD.

import os
import time

import renderdoc as rd

MAX_PASSES = 400


def name_of(obj, sdfile=None):
    """Nom d'une action, compatible avec les anciennes et nouvelles versions de RenderDoc."""
    if hasattr(obj, "GetName") and sdfile is not None:
        try:
            return obj.GetName(sdfile)
        except Exception:
            pass
    return getattr(obj, "customName", "") or getattr(obj, "name", "") or ""


def resource_id_of(descriptor):
    for attr in ("resource", "resourceId"):
        value = getattr(descriptor, attr, None)
        if value is not None:
            return value
    return rd.ResourceId.Null()


def bound_ids(items):
    """ResourceIds d'une liste de cibles, quel que soit le type renvoyé par RenderDoc."""
    out = []
    for item in items or []:
        rid = resource_id_of(item)
        if rid == rd.ResourceId.Null():
            inner = getattr(item, "descriptor", None)
            if inner is not None:
                rid = resource_id_of(inner)
        if rid != rd.ResourceId.Null():
            out.append(rid)
    return tuple(out)


def collect_actions(actions, out):
    for action in actions:
        out.append(action)
        if len(action.children) > 0:
            collect_actions(action.children, out)


def run(controller):
    sdfile = controller.GetStructuredFile()
    textures = {t.resourceId: t for t in controller.GetTextures()}
    names = {r.resourceId: r.name for r in controller.GetResources()}

    def describe(resource_id):
        if resource_id == rd.ResourceId.Null():
            return "-"
        tex = textures.get(resource_id)
        label = names.get(resource_id, str(resource_id))
        if tex is None:
            return label
        return "%s [%dx%d %s]" % (label, tex.width, tex.height, tex.format.Name())

    actions = []
    collect_actions(controller.GetRootActions(), actions)

    lines = []
    lines.append("Capture : %s" % pyrenderdoc.GetCaptureFilename())
    lines.append("Analyse : %s" % time.strftime("%Y-%m-%d %H:%M:%S"))
    lines.append("Actions : %d" % len(actions))
    lines.append("")

    passes = []
    current = None
    flags_draw = rd.ActionFlags.Drawcall
    flags_dispatch = rd.ActionFlags.Dispatch
    flags_copy = rd.ActionFlags.Copy | rd.ActionFlags.Resolve
    flags_clear = rd.ActionFlags.Clear
    flags_present = rd.ActionFlags.Present

    for action in actions:
        flags = action.flags
        if not (flags & (flags_draw | flags_dispatch | flags_copy | flags_clear | flags_present)):
            continue
        controller.SetFrameEvent(action.eventId, True)
        pipe = controller.GetPipelineState()
        d3d12 = controller.GetD3D12PipelineState()
        om = d3d12.outputMerger
        # Interface générique d'abord (stable entre versions), état D3D12 en secours.
        rts = bound_ids(pipe.GetOutputTargets()) or bound_ids(om.renderTargets)
        depth_list = bound_ids([pipe.GetDepthTarget()]) or bound_ids([om.depthTarget])
        depth = depth_list[0] if depth_list else rd.ResourceId.Null()
        viewport = "-"
        try:
            vp = pipe.GetViewport(0)
            viewport = "%dx%d" % (int(vp.width), int(vp.height))
        except Exception:
            pass
        uavs = ()
        if flags & flags_dispatch:
            try:
                uavs = bound_ids([u.descriptor for u in
                                  pipe.GetReadWriteResources(rd.ShaderStage.Compute)])
            except Exception:
                uavs = ()
        depth_test = bool(getattr(om.depthStencilState, "depthEnable", False))
        depth_write = bool(getattr(om.depthStencilState, "depthWrites", False))
        blend = any(bool(getattr(b, "enabled", False)) for b in getattr(om.blendState, "blends", []))

        kind = ("draw" if flags & flags_draw else
                "dispatch" if flags & flags_dispatch else
                "copy" if flags & flags_copy else
                "clear" if flags & flags_clear else "present")
        key = (kind, rts, depth, viewport) if kind == "draw" else (kind, action.eventId)
        if current is None or current["key"] != key:
            current = {
                "key": key, "kind": kind, "first": action.eventId, "last": action.eventId,
                "count": 0, "rts": rts, "depth": depth, "depth_test": 0, "depth_write": 0,
                "blend": 0, "label": name_of(action, sdfile), "viewport": viewport,
                "uavs": uavs,
            }
            passes.append(current)
        current["last"] = action.eventId
        current["count"] += 1
        current["depth_test"] += depth_test
        current["depth_write"] += depth_write
        current["blend"] += blend

    lines.append("Passes (groupes d'actions consécutives sur les mêmes cibles) : %d" % len(passes))
    lines.append("")
    for index, p in enumerate(passes[:MAX_PASSES]):
        if p["kind"] == "draw":
            lines.append("#%03d EID %d-%d  %d dessin(s)  viewport %s  test prof. %d  écriture prof. %d  "
                         "blend %d" % (index, p["first"], p["last"], p["count"], p["viewport"],
                                       p["depth_test"], p["depth_write"], p["blend"]))
            for rt in p["rts"]:
                lines.append("       couleur : %s" % describe(rt))
            lines.append("       profondeur : %s" % describe(p["depth"]))
        else:
            lines.append("#%03d EID %d  %s  %s" % (index, p["first"], p["kind"], p["label"]))
            for uav in p["uavs"]:
                lines.append("       écrit : %s" % describe(uav))
    if len(passes) > MAX_PASSES:
        lines.append("... %d passes de plus" % (len(passes) - MAX_PASSES))

    lines.append("")
    lines.append("Textures de profondeur :")
    for tex in textures.values():
        fmt = tex.format.Name()
        if "D24" in fmt or "D32" in fmt or "D16" in fmt or "R24G8" in fmt or "R32G8" in fmt:
            lines.append("  %s" % describe(tex.resourceId))

    capture = pyrenderdoc.GetCaptureFilename()
    report = os.path.splitext(capture)[0] + "_rapport2.txt"
    with open(report, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("Rapport écrit : " + report)


pyrenderdoc.Replay().BlockInvoke(run)
