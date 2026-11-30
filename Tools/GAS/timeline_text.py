# Reading a combat timeline's tracks from its export text (hitbox-tune 2026-11-30). Tracks are TInstancedStruct, which Python cannot walk, but
# FGSTN_CombatTimelineData.export_text() lists them and a struct can be rebuilt from a text slice with import_text(). Pure string helpers
# (unit-testable without the editor) plus hit_data_of_first_attack(), which needs unreal.
import re


def balanced(text, open_index):
    """Index just past the ')' matching the '(' at open_index; quotes are skipped"""
    depth, quoted, i = 0, False, open_index
    while i < len(text):
        c = text[i]
        if c == '"' and text[i - 1] != '\\':
            quoted = not quoted
        elif not quoted:
            if c == '(':
                depth += 1
            elif c == ')':
                depth -= 1
                if depth == 0:
                    return i + 1
        i += 1
    raise ValueError('unbalanced text from %d' % open_index)


def tracks(text, kind):
    """The text of every track of one kind, e.g. kind='Hitbox' -> ['(GroupName=..., StartFrame=4,EndFrame=8)', ...] in timeline order"""
    out = []
    marker = '/Script/GSTNCombatCore.GSTN_TimelineTrack_%s(' % kind
    i = text.find(marker)
    while i >= 0:
        start = i + len(marker) - 1
        end = balanced(text, start)
        out.append(text[start:end])
        i = text.find(marker, end)
    return out


def field(struct_text, name):
    """The value text of a top-level field of a struct text '(A=1,B=(..),...)'; None when absent. Nested structs come back with parens"""
    depth, quoted = 0, False
    i = 1
    while i < len(struct_text) - 1:
        c = struct_text[i]
        if c == '"' and struct_text[i - 1] != '\\':
            quoted = not quoted
        elif not quoted:
            if c == '(':
                depth += 1
            elif c == ')':
                depth -= 1
            elif depth == 0 and struct_text.startswith(name + '=', i) and struct_text[i - 1] in '(,':
                j = i + len(name) + 1
                if struct_text[j] == '(':
                    return struct_text[j:balanced(struct_text, j)]
                m = re.match(r'[^,)]*', struct_text[j:])
                return m.group(0)
        i += 1
    return None


def first_hitbox(track_text):
    """The struct text of the first hitbox of a hitbox track text, or None"""
    boxes = field(track_text, 'Hitboxes')
    if not boxes or boxes == '()':
        return None
    return boxes[1:balanced(boxes, 1)]


def frames(track_text):
    return int(field(track_text, 'StartFrame') or 0), int(field(track_text, 'EndFrame') or 0)


def vector(text, default=(0.0, 0.0, 0.0)):
    """'(X=1.0,Y=2.0,Z=3.0)' -> (1.0, 2.0, 3.0); missing components keep the default"""
    if not text:
        return default
    v = list(default)
    for k, idx in (('X', 0), ('Y', 1), ('Z', 2)):
        m = re.search(r'\b%s=([-0-9.eE+]+)' % k, text)
        if m:
            v[idx] = float(m.group(1))
    return tuple(v)


def hit_data_of_first_attack(data):
    """(unreal.GSTN_HitData, its text) of the first hitbox of the first hitbox track of a FGSTN_CombatTimelineData; (None, None) if none"""
    import unreal
    for t in tracks(data.export_text(), 'Hitbox'):
        box = first_hitbox(t)
        hit_text = field(box, 'Data') if box else None
        if hit_text:
            hit = unreal.GSTN_HitData()
            hit.import_text(hit_text)
            return hit, hit_text
    return None, None
