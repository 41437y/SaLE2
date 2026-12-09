# dirt2 - Trace des vecteurs de mouvement et de la profondeur, pour le DLSS.
#
# À lancer dans RenderDoc (qrenderdoc), capture ouverte :
#   Window > Python Shell > onglet « Run Scripts » > Open… (ce fichier) > Run
#
# Pour chaque action entre PREMIER_EID et DERNIER_EID, écrit à côté de la capture :
#   *_vecteurs_<plage>.txt : cibles, profondeur, textures lues par le pixel shader, et la valeur de
#                    quelques pixels (voiture, piste, ciel) dans chacune d'elles ;
#   *_shaders_<plage>.txt  : le désassemblage et les constantes des pixel shaders des dessins plein écran
#                    de la même plage (comment le jeu fabrique ses vecteurs de mouvement).
#
# Les EID sont ceux de a-frame3654.rdc ; pour une autre capture, ajuster les deux valeurs.

import os

import renderdoc as rd

PREMIER_EID = 2660      # Fin de la première bande de la scène (a-frame3654.rdc)…
DERNIER_EID = 2910      # …jusqu'au début de la seconde.
SHADERS_DEPUIS = 2660   # Désassemblage des pixel shaders à partir de cet EID.
MAX_SHADER_DRAWS = 24   # Pixel shaders différents désassemblés au plus.

# Points relevés, en pixels d'une image de 1280 de large : (nom, x, y). Tous dans la première
# bande (lignes 0 à 463), pour être lisibles aussi dans les cibles de rendu de la bande.
POINTS = [
    ("voiture", 640, 455),
    ("piste", 535, 370),
    ("gauche", 100, 420),
    ("droite", 1180, 420),
    ("ciel", 640, 60),
]


def collect(actions, out):
    for action in actions:
        out.append(action)
        if len(action.children) > 0:
            collect(action.children, out)


def rid_of(item):
    for obj in (item, getattr(item, "descriptor", None)):
        if obj is None:
            continue
        for attr in ("resource", "resourceId"):
            rid = getattr(obj, attr, None)
            if rid is not None and rid != rd.ResourceId.Null():
                return rid
    return rd.ResourceId.Null()


def ids(items):
    out = []
    for item in items or []:
        rid = rid_of(item)
        if rid != rd.ResourceId.Null() and rid not in out:
            out.append(rid)
    return out


def shader_inputs(pipe, stage):
    """Textures réellement lues par un étage (compatible 1.2x à 1.4x)."""
    try:
        used = pipe.GetReadOnlyResources(stage, True)
    except TypeError:
        used = pipe.GetReadOnlyResources(stage)
    out = []
    for entry in used or []:
        inner = getattr(entry, "resources", None)
        if inner is not None:  # Anciennes versions : tableaux de liaisons.
            out.extend(ids(inner))
        else:
            rid = rid_of(entry)
            if rid != rd.ResourceId.Null():
                out.append(rid)
    uniq = []
    for rid in out:
        if rid not in uniq:
            uniq.append(rid)
    return uniq


def pixel_values(controller, tex):
    values = []
    scale = tex.width / 1280.0
    for label, px, py in POINTS:
        x = min(int(px * scale), tex.width - 1)
        y = min(int(py * scale), tex.height - 1)
        try:
            v = controller.PickPixel(tex.resourceId, x, y, rd.Subresource(0, 0, 0),
                                     rd.CompType.Typeless)
            f = v.floatValue
            values.append("%s %.3f %.3f %.3f %.3f" % (label, f[0], f[1], f[2], f[3]))
        except Exception as error:
            values.append("%s ? (%s)" % (label, error))
            break
    return " | ".join(values)


def flatten(var, out, prefix=""):
    if len(var.members) > 0:
        for member in var.members:
            flatten(member, out, prefix + var.name + ".")
        return
    count = var.rows * var.columns
    out.append((prefix + var.name, [var.value.f32v[i] for i in range(count)]))


def ps_constants(controller, pipe):
    refl = pipe.GetShaderReflection(rd.ShaderStage.Pixel)
    lines = []
    if refl is None:
        return lines
    for index, block in enumerate(refl.constantBlocks):
        try:
            bind = pipe.GetConstantBlock(rd.ShaderStage.Pixel, index, 0)
            d = getattr(bind, "descriptor", bind)
            variables = controller.GetCBufferVariableContents(
                pipe.GetGraphicsPipelineObject(), refl.resourceId, rd.ShaderStage.Pixel,
                pipe.GetShaderEntryPoint(rd.ShaderStage.Pixel), index,
                getattr(d, "resource", getattr(d, "resourceId", rd.ResourceId.Null())),
                getattr(d, "byteOffset", 0), getattr(d, "byteSize", 0))
        except Exception as error:
            lines.append("  bloc %s : lecture impossible (%s)" % (block.name, error))
            continue
        values = []
        for var in variables:
            flatten(var, values)
        lines.append("  bloc %s" % block.name)
        for name, vals in values:
            if any(abs(v) > 1e-7 for v in vals):
                shown = vals if len(vals) <= 16 else vals[:16]
                lines.append("    %-40s %s" % (name, " ".join("%.6g" % v for v in shown)))
    return lines


def run(controller):
    sdfile = controller.GetStructuredFile()
    textures = {t.resourceId: t for t in controller.GetTextures()}
    names = {r.resourceId: r.name for r in controller.GetResources()}

    def describe(rid):
        tex = textures.get(rid)
        label = names.get(rid, str(rid))
        if tex is None:
            return label
        return "%s [%dx%d x%d %s]" % (label, tex.width, tex.height, tex.msSamp, tex.format.Name())

    actions = []
    collect(controller.GetRootActions(), actions)
    lines = ["Capture : %s" % pyrenderdoc.GetCaptureFilename(),
             "Plage : EID %d-%d" % (PREMIER_EID, DERNIER_EID), ""]
    shader_lines = ["Capture : %s" % pyrenderdoc.GetCaptureFilename(), ""]
    shader_draws = 0
    seen_shaders = set()
    targets = controller.GetDisassemblyTargets(True)

    for action in actions:
        eid = action.eventId
        if eid < PREMIER_EID or eid > DERNIER_EID:
            continue
        flags = action.flags
        is_draw = bool(flags & rd.ActionFlags.Drawcall)
        is_dispatch = bool(flags & rd.ActionFlags.Dispatch)
        is_copy = bool(flags & (rd.ActionFlags.Copy | rd.ActionFlags.Resolve))
        if not (is_draw or is_dispatch or is_copy):
            continue
        try:
            title = action.GetName(sdfile)
        except Exception:
            title = action.customName or ""
        controller.SetFrameEvent(eid, True)
        pipe = controller.GetPipelineState()
        lines.append("EID %d  %s  sommets %d" % (eid, title, action.numIndices))

        if is_copy:
            for label, rid in (("source", action.copySource), ("destination", action.copyDestination)):
                if rid != rd.ResourceId.Null():
                    lines.append("    %s : %s" % (label, describe(rid)))
            lines.append("")
            continue

        stage = rd.ShaderStage.Compute if is_dispatch else rd.ShaderStage.Pixel
        if is_draw:
            try:
                vp = pipe.GetViewport(0)
                lines.append("    viewport %dx%d à (%d,%d)" % (vp.width, vp.height, vp.x, vp.y))
            except Exception:
                pass
            for rid in ids(pipe.GetOutputTargets()):
                lines.append("    écrit couleur : %s" % describe(rid))
                if rid in textures:
                    lines.append("        %s" % pixel_values(controller, textures[rid]))
            depth = ids([pipe.GetDepthTarget()])
            for rid in depth:
                lines.append("    profondeur : %s" % describe(rid))
                if rid in textures:
                    lines.append("        %s" % pixel_values(controller, textures[rid]))
        else:
            try:
                for rid in ids([u.descriptor for u in pipe.GetReadWriteResources(stage)]):
                    lines.append("    écrit (UAV) : %s" % describe(rid))
            except Exception:
                pass
        for rid in shader_inputs(pipe, stage):
            lines.append("    lit : %s" % describe(rid))
            if rid in textures and textures[rid].width >= 256:
                lines.append("        %s" % pixel_values(controller, textures[rid]))
        lines.append("")

        refl = pipe.GetShaderReflection(rd.ShaderStage.Pixel) if is_draw else None
        if (refl is not None and eid >= SHADERS_DEPUIS and shader_draws < MAX_SHADER_DRAWS
                and refl.resourceId not in seen_shaders):
            seen_shaders.add(refl.resourceId)
            shader_draws += 1
            shader_lines.append("=" * 78)
            shader_lines.append("EID %d  %s  (pixel shader %s)" % (eid, title, refl.resourceId))
            shader_lines.extend(ps_constants(controller, pipe))
            if targets:
                try:
                    shader_lines.append(controller.DisassembleShader(
                        pipe.GetGraphicsPipelineObject(), refl, targets[0]))
                except Exception as error:
                    shader_lines.append("désassemblage impossible : %s" % error)
            shader_lines.append("")

    base = os.path.splitext(pyrenderdoc.GetCaptureFilename())[0]
    with open(base + "_vecteurs_%d-%d.txt" % (PREMIER_EID, DERNIER_EID), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    with open(base + "_shaders_%d-%d.txt" % (PREMIER_EID, DERNIER_EID), "w", encoding="utf-8") as f:
        f.write("\n".join(shader_lines) + "\n")
    print("Rapports écrits à côté de la capture (_vecteurs_ et _shaders_%d-%d.txt)" % (PREMIER_EID, DERNIER_EID))


pyrenderdoc.Replay().BlockInvoke(run)
