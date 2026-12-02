"""maior_loop.py: o maior loop seamless de cada laço, pelo procedimento do usuário (2026-11-29, "COMO CRIAR LOOPS SEAMLESS A PARTIR DE
VÍDEO — procedimento completo"; docs/SPRITE_STANDARD.md, "Laços seamless"). Substitui build/video-cut/seamless-loops.py (as pernas
pela silhueta) e build/video-cut/max_closed_loop.py.

ETAPA 2 (achar): os quadros do vídeo (o matte: src-NNNN.png + alpha-NNNN.png), em tons de cinza vezes o alfa (a textura, nunca só a
silhueta), reduzidos a ~480 px de largura, numa área FIXA (a união do alfa da sequência inteira; sem recentralizar). D[i, j] = a diferença
média de pixels entre os quadros i e j (todos contra todos). A emenda j -> i vale a média de D[i + t, j + t], t = -2..2 (a pose e a
direção do movimento). O limite: o percentil 90 das diferenças entre quadros vizinhos da própria sequência. Entre as emendas dentro do
limite, vence o maior intervalo j - i; o laço são os quadros i .. j - 1 (o quadro j NÃO entra: ele é o primeiro de novo). Mais de uma
direção no vídeo: o maior laço, marcar os quadros, repetir no resto. Nada de pés, passos ou chão.
Um andar que não é no lugar (sem `inPlace`) é medido como o corte o desenha: o corpo seguido de lado como o video_sprite.py faz.

ETAPA 6 (conferir, `loop_check`): nos quadros que o jogo desenha (o corte), a emenda (último -> primeiro) <= o percentil 90 das
diferenças entre vizinhos; o brilho da emenda <= o percentil 90 do brilho entre vizinhos; o salto de posição (o centro do alfa da figura
inteira) <= o maior movimento entre vizinhos; e o último quadro não é cópia do primeiro (o quadro duplicado trava a cada volta).
Se não passar: não remendar; registrar qual conferência falhou e em qual laço.

    python -I tools/scripts/sprites/maior_loop.py find <set> [--clip a,b]   os andares: o laço do limite e as opções longas (1.5/2/2.5x)
    python -I tools/scripts/sprites/maior_loop.py find <set> --clip move --set move=2-75   grava o escolhido nas cópias do conjunto
    python -I tools/scripts/sprites/maior_loop.py check [<set> ...]                   ETAPA 6 nos laços que o jogo usa (todos sem set)
"""
import importlib.util
import json
import os
import re
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SP = os.path.join(ROOT, "content", "sprites")
WIDTH = 480         # a largura da análise (o vídeo inteiro reduzido)
WINDOW = 2          # t = -2..2
MIN = 24            # um laço tem pelo menos 24 quadros (1 s): sem isso uma emenda de 1 quadro sempre "passa"
COPIES = ("cut.json", "cut-64-media.json", "cut-36-media.json", "cut-cine-media.json", "cut-media.json", "cut-leve-passo.json")
REPORT = os.path.join(ROOT, "build", "video-cut", "maior-loop-check.json")


def _video_sprite():
    s = importlib.util.spec_from_file_location("video_sprite", os.path.join(os.path.dirname(os.path.abspath(__file__)), "video_sprite.py"))
    m = importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


# ---------------------------------------------------------------- ETAPA 6

def _lin(v):
    v = v / 255.0
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


def loop_check(frames):
    """ETAPA 6, numérica, nos quadros RGBA (float ou uint8, todos do mesmo tamanho: um recorte) de um laço, na ordem em que o jogo os
    toca. Devolve os números e `ok` / `failed` (a lista do que falhou)."""
    n = len(frames)
    if n < 3:
        return {"ok": False, "failed": ["menos de 3 quadros"], "frames": n}
    h, w = frames[0].shape[:2]
    k = max(1, int(round(max(h, w) / WIDTH)))  # a análise reduzida, igual em todos os quadros
    small, lum, pos = [], [], []
    for f in frames:
        f = np.asarray(f, np.float32)
        a = f[..., 3] / 255.0
        g = f[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32) / 255.0
        p = (g * a)[: h - h % k, : w - w % k].reshape(h // k, k, w // k, k).mean((1, 3))
        small.append(np.concatenate([p.ravel(), a[: h - h % k, : w - w % k].reshape(h // k, k, w // k, k).mean((1, 3)).ravel()]))
        solid = f[..., 3] >= 250
        lum.append(float((_lin(f[..., :3][solid].astype(np.float64)) @ np.array([0.2126, 0.7152, 0.0722])).mean()) if solid.any() else 0.0)
        ys, xs = np.nonzero(a > 0.5)
        pos.append((float(xs.mean()), float(ys.mean())) if len(xs) else (0.0, 0.0))
    small = np.array(small)
    neigh = np.array([np.abs(small[i + 1] - small[i]).mean() for i in range(n - 1)])
    seam = float(np.abs(small[0] - small[-1]).mean())
    lim = float(np.percentile(neigh, 90))
    lum = np.array(lum)
    lneigh = np.abs(np.diff(lum))
    lseam = float(abs(lum[0] - lum[-1]))
    llim = float(np.percentile(lneigh, 90))
    pos = np.array(pos)
    pneigh = np.sqrt((np.diff(pos, axis=0) ** 2).sum(1))
    pseam = float(np.sqrt(((pos[0] - pos[-1]) ** 2).sum()))
    plim = float(pneigh.max())
    failed = []
    if seam > lim:
        failed.append("emenda")
    if seam < 0.15 * float(np.median(neigh)):
        failed.append("quadro duplicado")
    if lseam > llim + 1e-6:
        failed.append("pisco de luz")
    if pseam > plim + 0.5:
        failed.append("salto de posição")
    return {"ok": not failed, "failed": failed, "frames": n,
            "seam": round(seam / max(lim, 1e-9), 3),          # a emenda em partes do limite (p90 dos vizinhos): <= 1 passa
            "light": round(lseam / max(llim, 1e-9), 3),
            "position": [round(pseam, 2), round(plim, 2)]}     # o salto e o maior movimento entre vizinhos (px do recorte)


# ---------------------------------------------------------------- ETAPA 2

def _frames(src, idx):
    out = []
    for i in idx:
        out.append((os.path.join(src, f"src-{i:04d}.png"), os.path.join(src, f"alpha-{i:04d}.png")))
    return out


def analysis(src, first, last, in_place=True, vs=None):
    """Os quadros first..last do matte, cinza x alfa e o alfa, reduzidos a WIDTH px de largura, numa área fixa (a união do alfa)."""
    idx = list(range(first, last + 1))
    gray, alpha = [], []
    for sp, ap in _frames(src, idx):
        alpha.append(np.asarray(Image.open(ap).convert("L")))
        gray.append(np.asarray(Image.open(sp).convert("L")))
    if not in_place:
        # o andar que atravessa o vídeo: o corpo seguido de lado como o corte faz (video_sprite.py, kind walk), para medir o que o
        # jogo desenha
        vs = vs or _video_sprite()
        h, w = alpha[0].shape
        hd, ft = vs.head_and_feet(alpha[0])
        rows = (hd + int((ft - hd) * 0.08), hd + int((ft - hd) * 0.40))
        ys, xs = np.nonzero(alpha[0][rows[0]:rows[1]] > 128)
        mid = int(np.median(xs))
        cols = (max(0, mid - 110), min(w, mid + 110))
        # by the body's texture, as the cut does for these walks (the alpha of a big solid body matches every shift)
        trk = [g.astype(np.float32) * (a > 128) for g, a in zip(gray, alpha)]
        off = [0]
        for i in range(1, len(alpha)):
            off.append(off[-1] - vs.body_shift(trk[i - 1], trk[i], rows, cols))
        alpha = [vs.shifted(a, o, 0) for a, o in zip(alpha, off)]
        gray = [vs.shifted(g, o, 0) for g, o in zip(gray, off)]
    h, w = alpha[0].shape
    k = max(1, int(round(w / WIDTH)))
    m = np.zeros((h, w), bool)
    for a in alpha:
        m |= a > 64
    ys, xs = np.nonzero(m)
    y0, y1 = max(0, ys.min() - 8), min(h, ys.max() + 9)
    x0, x1 = max(0, xs.min() - 8), min(w, xs.max() + 9)
    y1 -= (y1 - y0) % k
    x1 -= (x1 - x0) % k
    F = []
    for g, a in zip(gray, alpha):
        g = g[y0:y1, x0:x1].astype(np.float32) / 255.0
        a = a[y0:y1, x0:x1].astype(np.float32) / 255.0
        hh, ww = g.shape
        F.append(np.concatenate([(g * a).reshape(hh // k, k, ww // k, k).mean((1, 3)).ravel(),
                                 a.reshape(hh // k, k, ww // k, k).mean((1, 3)).ravel()]))
    return np.array(F, np.float32)


def matrix(F):
    n = len(F)
    D = np.zeros((n, n), np.float32)
    for i in range(n):
        D[i] = np.abs(F - F[i]).mean(1)
    return D


def seams(D):
    """S[i, j] = a média de D[i + t, j + t], t = -WINDOW..WINDOW (só os t dentro da sequência; pelo menos 3)."""
    n = len(D)
    S = np.full((n, n), np.inf, np.float32)
    tot = np.zeros((n, n), np.float64)
    cnt = np.zeros((n, n), np.int32)
    for t in range(-WINDOW, WINDOW + 1):
        lo, hi = max(0, -t), min(n, n - t)
        tot[lo:hi, lo:hi] += D[lo + t:hi + t, lo + t:hi + t]
        cnt[lo:hi, lo:hi] += 1
    ok = cnt >= 3
    S[ok] = (tot[ok] / cnt[ok]).astype(np.float32)
    return S


def loops(D, segments=None):
    """Os laços da sequência (ETAPA 2): o maior; os quadros dele marcados; de novo no resto, até não haver laço de MIN+ quadros.
    Devolve [(i, j, emenda / limite)], o laço = i .. j - 1."""
    n = len(D)
    neigh = np.array([D[k, k + 1] for k in range(n - 1)])
    # a camera cut (a combo video's two halves, 119 -> 120): a neighbour step over 5x the median splits the sequence there; the limit
    # is the p90 of the steps of the motion itself, the cut left out
    cuts = [k for k in range(n - 1) if neigh[k] > 5 * float(np.median(neigh))]
    lim = float(np.percentile(np.delete(neigh, cuts) if len(cuts) < n - 2 else neigh, 90))
    S = seams(D)
    if not segments:
        edges = [-1] + cuts + [n - 1]
        segments = [(edges[q] + 1, edges[q + 1]) for q in range(len(edges) - 1) if edges[q + 1] - edges[q] >= MIN + 1]
    todo = list(segments)
    found = []
    while todo:
        a, b = todo.pop(0)
        best = None
        for i in range(a, b + 1):
            for j in range(b, i + MIN - 1, -1):  # j <= b: o quadro j é real e fica fora do laço
                if best and j - i < best[0]:
                    break
                if S[i, j] <= lim:
                    cand = (j - i, -float(S[i, j]), i, j)
                    if not best or cand > best:
                        best = cand
                    break
        if not best:
            continue
        L, s, i, j = best
        found.append((i, j, round(-s / lim, 3)))
        if i - a >= MIN:
            todo.append((a, i - 1))
        if b - j + 1 >= MIN:
            todo.append((j, b))
    return found, lim


def _stretch_hint(c):
    """O trecho do vídeo onde o laço vive, quando o spec ou o max-loops.py o registrou (o andar inteiro do vídeo)."""
    for k in ("maxClosedLoop", "maxLoop"):
        m = re.search(r" on (\d+)-(\d+)", str(c.get(k, "")))
        if m:
            return int(m.group(1)), int(m.group(2))
    return None


def _ranges():
    p = os.path.join(ROOT, "build", "video-cut", "max-loops.py")
    try:
        t = open(p, encoding="utf-8").read()
        m = re.search(r"^RANGES = (\{.*?^\})", t, re.S | re.M)
        return eval(m.group(1), {})  # o dicionário literal do max-loops.py (números e nomes)
    except Exception:
        return {}


def find(set_name, only=(), write=False):
    spec_path = os.path.join(SP, set_name, "cut.json")
    spec = json.load(open(spec_path, encoding="utf-8"))
    vs = _video_sprite()
    rng = _ranges().get(set_name, {})
    rows = []
    groups = {}
    for c in spec["clips"]:
        if c.get("mode") != "loop" or "src" not in c or "zeroFrame" in c or (only and c["clip"] not in only):
            continue
        if c.get("kind") != "walk":
            # a parada NUNCA encolhe (o usuário, 2026-11-29: "como pode existir um idle de 30 frames"): o trecho bom inteiro em
            # `pingpong` (ida e volta: sem emenda); este script não mexe nela
            rows.append((c["clip"], (c["first"], c["last"]), None, "parada: o trecho inteiro em pingpong, nunca um pedaço (não mexido)"))
            continue
        groups.setdefault((c["src"], bool(c.get("inPlace")) or c.get("kind") != "walk"), []).append(c)
    for (src, in_place), clips in groups.items():
        d = os.path.join(ROOT, src)
        have = sorted(int(f[4:8]) for f in os.listdir(d) if f.startswith("src-") and os.path.exists(os.path.join(d, "alpha-" + f[4:])))
        # o domínio: o trecho registrado do andar (max-loops.py RANGES / a nota do spec); senão o vídeo inteiro menos os quadros dos
        # outros clipes do conjunto (golpe, dano, queda do mesmo vídeo). A parada fica no trecho dela (o que ele tirou fica de fora).
        used = set()
        for o in spec["clips"]:
            if o.get("src") == src and o.get("mode") != "loop":
                used.update(range(o["first"], o["last"] + 1))
        for c in clips:
            hint = rng.get(c["clip"]) or _stretch_hint(c)
            if c.get("kind") != "walk":
                hint = (c["first"], c["last"])
            lo, hi = hint if hint else (have[0], have[-1])
            dom = [f for f in range(lo, hi + 1) if f not in used and f in set(have)]
            if len(dom) < MIN + 1 or dom[-1] - dom[0] + 1 != len(dom):
                # um domínio com buraco: o maior pedaço inteiro dele
                runs, cur = [], [dom[0]] if dom else []
                for f in dom[1:]:
                    if f == cur[-1] + 1:
                        cur.append(f)
                    else:
                        runs.append(cur)
                        cur = [f]
                if cur:
                    runs.append(cur)
                dom = max(runs, key=len) if runs else []
            if len(dom) < MIN + 1:
                rows.append((c["clip"], (c["first"], c["last"]), None, f"o trecho tem {len(dom)} quadros: menos que {MIN + 1}"))
                continue
            F = analysis(d, dom[0], dom[-1], in_place=in_place, vs=vs)
            found, lim = loops(matrix(F))
            if not found:
                rows.append((c["clip"], (c["first"], c["last"]), None, "nenhum laço dentro do limite rígido (ver as opções)"))
            else:
                # o laço do clipe: o que mais cobre o trecho dele de agora (num vídeo de duas direções, cada clipe a sua)
                cur = set(range(c["first"], c["last"] + 1))
                i, j, s = max(found, key=lambda x: (len(cur & set(range(dom[0] + x[0], dom[0] + x[1]))), x[1] - x[0]))
                new = (dom[0] + i, dom[0] + j - 1)
                rows.append((c["clip"], (c["first"], c["last"]), new,
                             f"{new[1] - new[0] + 1} quadros (antes {c['last'] - c['first'] + 1}), emenda {s:.2f} do limite, trecho {dom[0]}-{dom[-1]}"))
            # the criterion (docs/SPRITE_STANDARD.md): the strict limit gives short loops he calls "lixo"; the longest loops at the
            # seams his approved Aldric has (side 2.00x, down 1.86x, up 1.32x), for the agent to choose per unit and tell him
            D = matrix(F)
            neigh = np.array([D[k, k + 1] for k in range(len(D) - 1)])
            lim2 = float(np.percentile(neigh, 90))
            S = seams(D)
            m = len(D)
            cur_j = c["last"] - dom[0] + 1
            cur = f"{float(S[c['first'] - dom[0], cur_j]) / lim2:.2f}x" if 0 <= c["first"] - dom[0] and cur_j < m else "?"
            opts = []
            for t in (1.5, 2.0, 2.5):
                best = max(((jj - ii, -float(S[ii, jj]), ii, jj) for ii in range(m) for jj in range(ii + MIN, m) if S[ii, jj] <= t * lim2),
                           default=None)
                if best:
                    opts.append(f"<= {t}x: {dom[0] + best[2]}-{dom[0] + best[3] - 1} ({best[0]} q, {-best[1] / lim2:.2f}x)")
            print(f"{set_name:<22} {c['clip']:<16} agora {c['first']}-{c['last']} volta {cur}; opções " + "; ".join(opts), flush=True)
    for clip, old, new, why in rows:
        print(f"{set_name:<22} {clip:<16} {str(old):<12} -> {str(new):<12} {why}", flush=True)
    if not write:
        return rows
    # only what the agent chose for this unit (--set clip=first-last), never the strict limit's loop on its own
    by = {k: tuple(int(x) for x in v.split("-")) for k, v in (write or {}).items()}
    for f in COPIES:
        p = os.path.join(SP, set_name, f)
        if not by or not os.path.exists(p):
            continue
        t = open(p, encoding="utf-8").read()
        dd = json.loads(t)
        for c in dd["clips"]:
            if c.get("clip") in by and c.get("mode") == "loop":
                c["first"], c["last"] = by[c["clip"]]
                c["maiorLoop"] = "o maior loop seamless (tools/scripts/sprites/maior_loop.py, o procedimento de 2026-11-29)"
        ea = all(ord(ch) < 128 for ch in t)  # the file's own way: escaped or plain accents
        m = re.search(r'\n( +)"', t)
        open(p + ".tmp", "w", encoding="utf-8").write(json.dumps(dd, indent=len(m.group(1)) if m else 1, ensure_ascii=ea) + "\n")
        os.replace(p + ".tmp", p)
    print(f"{set_name}: gravado em {len(by)} clipes" if by else f"{set_name}: nada muda", flush=True)
    return rows


# ---------------------------------------------------------------- the game's loops

def game_specs():
    ov = json.load(open(os.path.join(ROOT, "content", "sprite-overrides.json"), encoding="utf-8"))
    out = []
    for e in ov["sets"]:
        if any(k.startswith("unused") for k in e) or not e.get("cut"):
            continue
        p = os.path.join(ROOT, e["cut"])
        if os.path.exists(p) and p not in [x[1] for x in out]:
            out.append((e["set"], p))
    return out


def check(sets=()):
    report = {}
    for name, p in game_specs():
        base = os.path.basename(os.path.dirname(p))
        if sets and base not in sets and name not in sets:
            continue
        spec = json.load(open(p, encoding="utf-8"))
        rp = os.path.join(os.path.dirname(p), spec.get("result", "cut-result.json"))
        if not os.path.exists(rp):
            continue
        res = json.load(open(rp, encoding="utf-8"))["clips"]
        for c in spec["clips"]:
            if c.get("mode") != "loop" or c["clip"] not in res or "sheet" in c:
                continue  # uma folha da Hydra entra inteira, como o JSON dela diz: não se mede
            r = res[c["clip"]]
            try:
                fr = [np.asarray(Image.open(os.path.join(ROOT, r["pattern"].replace("{}", str(k + 1)))).convert("RGBA"))
                      for k in range(r["frames"])]
            except OSError as e:
                print(f"{name} {c['clip']}: sem os quadros ({e})", flush=True)
                continue
            if len({f.shape for f in fr}) > 1:
                q = {"ok": False, "failed": ["recorte diferente por quadro"], "frames": len(fr)}
            else:
                q = loop_check(fr)
            key = f"{base}/{os.path.basename(p)}"
            report.setdefault(key, {})[c["clip"]] = q
            print(f"{key:<44} {c['clip']:<16} {'ok' if q['ok'] else 'FALHOU: ' + ', '.join(q['failed']):<40} "
                  f"emenda {q.get('seam')} luz {q.get('light')} posição {q.get('position')}", flush=True)
    old = {}
    if sets and os.path.exists(REPORT):
        old = json.load(open(REPORT, encoding="utf-8"))
    old.update(report)
    open(REPORT + ".tmp", "w", encoding="utf-8").write(json.dumps(old, indent=1, ensure_ascii=False) + "\n")
    os.replace(REPORT + ".tmp", REPORT)
    n = sum(len(v) for v in report.values())
    bad = sum(1 for v in report.values() for q in v.values() if not q["ok"])
    print(f"{n} laços conferidos, {bad} falharam; {REPORT}", flush=True)


if __name__ == "__main__":
    if len(sys.argv) < 2 or sys.argv[1] not in ("find", "check"):
        raise SystemExit(__doc__)
    if sys.argv[1] == "check":
        check(tuple(sys.argv[2:]))
    else:
        args = sys.argv[2:]
        only = ()
        if "--clip" in args:
            only = tuple(args[args.index("--clip") + 1].split(","))
        chosen = dict(a.split("=", 1) for k, a in enumerate(args) if k and args[k - 1] == "--set")  # --set move=2-75 (repeatable)
        find(args[0], only, chosen)
