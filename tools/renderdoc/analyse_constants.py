# dirt2 - Constantes des vertex shaders de la scène, pour trouver les matrices de caméra.
#
# À lancer dans RenderDoc (qrenderdoc), capture ouverte :
#   Window > Python Shell > onglet « Run Scripts » > Open… (ce fichier) > Run
#
# Pour les dessins de la scène principale (viewport de 1280 de large avec profondeur), écrit à
# côté de la capture les constantes flottantes des vertex shaders (registres c0 et suivants de la
# Xbox 360), et signale les registres qui restent identiques d'un dessin à l'autre : la matrice
# vue-projection de la caméra y figure en général, les matrices par objet changent.

import os

import renderdoc as rd

MAX_DRAWS = 40          # Dessins de la scène relevés.
MAX_VECTORS = 64        # Registres float4 relevés par dessin.
SCENE_MIN_WIDTH = 1200  # Largeur de viewport de la scène (1280 en 1x, 2560 en 2x).


def bound_ids(items):
    out = []
    for item in items or []:
        for attr in ("resource", "resourceId"):
            rid = getattr(item, attr, None)
            if rid is not None and rid != rd.ResourceId.Null():
                out.append(rid)
                break
    return out


def collect(actions, out):
    for action in actions:
        out.append(action)
        if len(action.children) > 0:
            collect(action.children, out)


def flatten(var, out):
    """Valeurs float d'une variable de constant buffer, membres compris."""
    if len(var.members) > 0:
        for member in var.members:
            flatten(member, out)
        return
    count = var.rows * var.columns
    for i in range(count):
        out.append(var.value.f32v[i])


def vs_constants(controller, pipe):
    """Premières constantes float du premier constant buffer du vertex shader."""
    refl = pipe.GetShaderReflection(rd.ShaderStage.Vertex)
    if refl is None:
        return None, ""
    for index, block in enumerate(refl.constantBlocks):
        name = block.name
        # Les constantes flottantes de la Xbox 360 : le plus gros bloc, ou celui nommé « float ».
        if "float" not in name.lower() and len(refl.constantBlocks) > 1:
            continue
        bind = pipe.GetConstantBlock(rd.ShaderStage.Vertex, index, 0)
        descriptor = getattr(bind, "descriptor", bind)
        resource = getattr(descriptor, "resource", getattr(descriptor, "resourceId", None))
        offset = getattr(descriptor, "byteOffset", 0)
        size = getattr(descriptor, "byteSize", 0)
        variables = controller.GetCBufferVariableContents(
            pipe.GetGraphicsPipelineObject(), refl.resourceId, rd.ShaderStage.Vertex,
            pipe.GetShaderEntryPoint(rd.ShaderStage.Vertex), index, resource, offset, size)
        values = []
        for var in variables:
            flatten(var, values)
        return values, name
    return None, ""


def run(controller):
    actions = []
    collect(controller.GetRootActions(), actions)
    lines = []
    records = []
    for action in actions:
        if not (action.flags & rd.ActionFlags.Drawcall):
            continue
        controller.SetFrameEvent(action.eventId, True)
        pipe = controller.GetPipelineState()
        try:
            vp = pipe.GetViewport(0)
        except Exception:
            continue
        if vp.width < SCENE_MIN_WIDTH or vp.width > 8000:
            continue
        if not bound_ids([pipe.GetDepthTarget()]):
            continue
        try:
            values, block = vs_constants(controller, pipe)
        except Exception as error:  # Une version de l'API différente : on le note et on continue.
            lines.append("EID %d : lecture impossible (%s)" % (action.eventId, error))
            continue
        if not values:
            continue
        records.append((action.eventId, int(vp.width), int(vp.height), block,
                        values[:MAX_VECTORS * 4]))
        if len(records) >= MAX_DRAWS:
            break

    lines.insert(0, "Capture : %s" % pyrenderdoc.GetCaptureFilename())
    lines.insert(1, "Dessins de la scène relevés : %d" % len(records))
    lines.insert(2, "")

    if records:
        # Registres identiques dans tous les dessins relevés.
        vectors = min(len(r[4]) for r in records) // 4
        stable = []
        for reg in range(vectors):
            first = records[0][4][reg * 4:reg * 4 + 4]
            if all(r[4][reg * 4:reg * 4 + 4] == first for r in records[1:]):
                if any(abs(v) > 1e-6 for v in first):
                    stable.append(reg)
        lines.append("Registres identiques dans tous les dessins (non nuls) : %s" %
                     ", ".join("c%d" % r for r in stable))
        lines.append("")

    for eid, width, height, block, values in records:
        lines.append("EID %d  viewport %dx%d  bloc %s" % (eid, width, height, block))
        for reg in range(len(values) // 4):
            v = values[reg * 4:reg * 4 + 4]
            if any(abs(x) > 1e-6 for x in v):
                lines.append("  c%-3d % 12.6f % 12.6f % 12.6f % 12.6f" % (reg, v[0], v[1], v[2], v[3]))
        lines.append("")

    capture = pyrenderdoc.GetCaptureFilename()
    report = os.path.splitext(capture)[0] + "_constantes.txt"
    with open(report, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("Rapport écrit : " + report)


pyrenderdoc.Replay().BlockInvoke(run)
