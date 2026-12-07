"""motchill — hai kiểu giao diện, cùng một module:

- WordPress, theme "ophim" (motchillxw.cc, motchillxo.im, ... từ 12/2026): tập là các link
  /phim/<tên>/tap-<số>-sv-<bản>. Hai biến thể:
    * xw: trang xem tập liệt kê mọi tập kèm link sẵn (data-ophim-m3u8 / data-ophim-embed),
      các bản là nguồn phát "VIP#1", "VIP#2".
    * xo: link tập không kèm video; bản là Vietsub / Thuyết minh (__OPHIM_VOICE_SERVERS),
      link m3u8 nằm trong trang của từng tập (a.streaming-server data-link).
- Next.js (motchilll.ch, ... trước đó): danh sách tập nằm trong dữ liệu JSON của trang,
  link video lấy từ player api.clubc.live/embed/<id> (encrypted_url, mã hoá XOR với
  khoá cố định)."""
import html as htmllib
import json
import re
from urllib.parse import urljoin

from . import kkphim
from .common import episode, fetch, host, origin, video

NAME = "motchill"

API_BASE = "https://api.clubc.live"     # hàm wN() trong chunk JS của trang
XOR_KEY = b"mySecretKey2024"            # khoá giải encrypted_url (media_player.js)


def matches(url):
    return "motchill" in host(url)


def _movie_slug(url):
    m = re.search(r"/(?:xem-)?phim/([^/?#]+)", url)      # /phim/<tên> hoặc /xem-phim/<tên>/tap-..
    if not m:
        raise RuntimeError("URL không đúng dạng /phim/<tên-phim>.")
    return m.group(1)


def _episodes_json(html):
    """Lấy mảng "episodes" dài nhất trong payload RSC của Next.js (chuỗi JSON
    bị escape). Trang còn có các phim liên quan với "episodes":[] rỗng."""
    best = []
    pos = 0
    while True:
        i = html.find('\\"episodes\\":[', pos)
        if i < 0:
            break
        start = html.index("[", i)
        depth = 0
        for j in range(start, len(html)):
            c = html[j]
            if c == "[":
                depth += 1
            elif c == "]":
                depth -= 1
                if depth == 0:
                    break
        pos = j
        try:
            arr = json.loads(json.loads('"' + html[start:j + 1] + '"'))
        except ValueError:
            continue
        if len(arr) > len(best):
            best = arr
    return best


def _next_episodes(page_url, html):
    slug = _movie_slug(page_url)
    base = origin(page_url)
    eps = _episodes_json(html)
    if not eps:
        # Trang giới thiệu phim không chứa danh sách tập → mở trang xem tập đầu
        m = re.search(r'href="((?:https?://[^"/]+)?/phim/%s/[^"]+)"' % re.escape(slug), html)
        if m:
            eps = _episodes_json(fetch(urljoin(base + "/", m.group(1))))
    if not eps:
        raise RuntimeError("Không tìm thấy danh sách tập trong trang.")
    # Phim có nhiều bản (Thuyết minh, Phụ đề...) thì motchill liệt kê mỗi bản thành
    # một tập riêng → gộp lại theo số tập, bản ưu tiên (Lồng tiếng → Thuyết minh → Vietsub) đứng đầu.
    groups = {}
    for e in eps:
        name = e.get("name", "")
        num = re.search(r"(\d+)", name)
        groups.setdefault(int(num.group(1)) if num else name, []).append(e)
    result = []
    for key, vers in groups.items():
        vers.sort(key=lambda v: kkphim.rank(v.get("server", "")))
        first = vers[0]
        name = first.get("name", "")
        ban = [{"server": v.get("server", ""), "id": v.get("id"),
                "kieu": v.get("type", "m3u8"), "link": v.get("link", ""),
                "url": f"{base}/phim/{slug}/{v['slug']}"} for v in vers]
        result.append(episode(
            name.replace("Tập", "").strip() or name,
            (0, key) if isinstance(key, int) else (1, 0),
            ban[0]["url"], id=first.get("id"), server=first.get("server"), ban=ban))
    result.sort(key=lambda e: e["so"])
    return result


def _decrypt(hex_str):
    data = bytes.fromhex(hex_str)
    return bytes(c ^ XOR_KEY[i % len(XOR_KEY)] for i, c in enumerate(data)).decode()


def _embed_link(ep_id, referer):
    html = fetch(f"{API_BASE}/embed/{ep_id}", referer)
    m = re.search(r'"encrypted_url"\s*:\s*"([0-9a-fA-F]+)"', html)
    if not m:
        raise RuntimeError("Không tìm thấy link video trong player.")
    url = _decrypt(m.group(1))
    if not url.startswith("http"):
        raise RuntimeError("Giải mã link thất bại (có thể trang đã đổi khoá).")
    return url


def _next_video_url(ep):
    """Ưu tiên Lồng tiếng → Thuyết minh → Vietsub; bản kế tiếp làm dự phòng. Các bản
    lấy từ motchill và từ kkphim (nơi motchill lấy video)."""
    if not ep.get("ban"):                # chỉ có URL → tra lại trong danh sách tập
        match = [e for e in get_episodes(ep["url"])
                 if any(v["url"] == ep["url"] for v in e["ban"])]
        if not match:
            raise RuntimeError("Không tìm thấy tập này trong danh sách.")
        ep = match[0]
    referer = origin(ep["url"]) + "/"
    own, last_err = [], None
    for v in ep["ban"]:
        if v["kieu"] == "embed":
            continue
        try:
            own.append((v["server"], _embed_link(v["id"], referer)))
        except Exception as e:
            last_err = e
    if not own:
        embeds = [v["link"] for v in ep["ban"]
                  if v["kieu"] == "embed" and v["link"].startswith("http")]
        if embeds:
            return video(embeds[0], "embed")
        raise last_err or RuntimeError("Không tìm thấy link video.")
    return kkphim.best_video(_movie_slug(ep["url"]), ep["so"][1], own)


# ---------------------------------------------------------------- WordPress (ophim)

# motchillxw/xo: /phim/<tên>/tap-1-sv-0 ; motchilldo: /xem-phim/<tên>/tap-01-sv-0/
_TAP = re.compile(r'<a\b[^>]*?\shref="([^"]*/(?:xem-)?phim/([^/"]+)/tap-([^"/]+?)-sv-(\d+)/?)"[^>]*>')
_SOURCE = re.compile(r'<a\b[^>]*\bclass="[^"]*\bstreaming-server\b[^"]*"[^>]*>')


def _attr(tag, name):
    m = re.search(r'(?<![-\w])%s="([^"]*)"' % re.escape(name), tag)
    return htmllib.unescape(m.group(1)) if m else ""


def _server_names(html):
    """{số bản (sv): tên} — "Vietsub", "Thuyết minh" (biến thể xo) hoặc "VIP#1" (xw)."""
    names = {}
    m = re.search(r"__OPHIM_VOICE_SERVERS\s*=\s*(\[.*?\])\s*;", html, re.S)
    if m:
        try:
            for v in json.loads(m.group(1)):
                names[str(v.get("key"))] = v.get("name") or ""
        except ValueError:
            pass
    # Mỗi khối tập có tiêu đề '<i class="fa fa-film"></i> VIP#1:' (xw) / 'Vietsub:' (motchilldo); khối là
    # của bản sv của link tập đầu tiên ngay sau tiêu đề (motchilldo không ghi data-ophim-server).
    for m in re.finditer(r'<div class="server-episode-block">(.*?)</div>', html, re.S):
        label = re.sub(r"<[^>]+>", "", m.group(1)).strip(" :\r\n\t")
        tap = _TAP.search(html, m.end())
        if label and tap:
            names.setdefault(tap.group(4), label)
    return names


def _wp_episodes(html, slug):
    names = _server_names(html)
    found = {}                                  # (số tập, sv) → bản
    for m in _TAP.finditer(html):
        url, s, label, sv = m.groups()
        if s != slug:
            continue
        num = re.fullmatch(r"0*(\d+)", label)
        key = int(num.group(1)) if num else label.lower()
        tag = m.group(0)
        v = found.setdefault((key, sv), {"server": names.get(sv) or f"Server {int(sv) + 1}",
                                         "sv": sv, "url": url, "wp": True, "m3u8": "", "embed": ""})
        # cùng một tập có thể có nhiều link (nút Xem, tập đang xem, danh sách): giữ link kèm video
        v["m3u8"] = v["m3u8"] or _attr(tag, "data-ophim-m3u8")
        v["embed"] = v["embed"] or _attr(tag, "data-ophim-embed")
    groups = {}
    for (key, _sv), v in found.items():
        groups.setdefault(key, []).append(v)
    result = []
    for key, vers in groups.items():
        vers.sort(key=lambda v: (kkphim.rank(v["server"]), int(v["sv"])))
        is_num = isinstance(key, int)
        result.append(episode(str(key) if is_num else key.capitalize(),
                              (0, key) if is_num else (1, 0),
                              vers[0]["url"], server=vers[0]["server"], ban=vers))
    result.sort(key=lambda e: (e["so"], e["tap"]))
    return result


def get_episodes(page_url):
    slug = _movie_slug(page_url)
    html = fetch(page_url)
    if '\\"episodes\\":[' in html:            # giao diện Next.js cũ
        return _next_episodes(page_url, html)
    if "/tap-" not in page_url:
        # Trang giới thiệu phim chỉ có nút Xem tới tập đầu → danh sách đủ nằm ở trang xem tập
        m = _TAP.search(html)
        if m and m.group(2) == slug:
            html = fetch(m.group(1), page_url)
    eps = _wp_episodes(html, slug)
    if not eps:
        raise RuntimeError("Không tìm thấy danh sách tập trong trang.")
    return eps


def _wp_video_url(ep):
    referer = origin(ep["url"]) + "/"
    own, embeds, last_err = [], [], None
    for v in ep["ban"]:
        links = []
        if v.get("m3u8"):
            links.append(("m3u8", v["m3u8"]))
        else:
            try:
                page = fetch(v["url"], referer)
            except Exception as e:
                last_err = e
                continue
            for tag in _SOURCE.findall(page):
                # biến thể xw liệt kê nguồn của mọi bản trên trang: chỉ lấy của bản này
                if _attr(tag, "data-server") not in ("", v["sv"]):
                    continue
                links.append((_attr(tag, "data-type"), _attr(tag, "data-link")))
        for kind, link in links:
            if not link.startswith("http"):
                continue
            if kind == "m3u8" or ".m3u8" in link.split("?")[0]:
                own.append((v["server"], link))
            else:
                embeds.append(link)
        if v.get("embed", "").startswith("http"):
            embeds.append(v["embed"])
    num = ep["so"][1] if ep["so"][0] == 0 else None
    if own:
        return kkphim.best_video(_movie_slug(ep["url"]), num, own)
    # Tập mới đăng tên chưa có video (data-link rỗng) → thử kho kkphim, nơi motchill lấy video
    try:
        return kkphim.best_video(_movie_slug(ep["url"]), num, [])
    except RuntimeError:
        pass
    if embeds:
        return video(embeds[0], "embed")
    raise last_err or RuntimeError("Tập này chưa có video trên trang (server chưa có link).")


def get_video_url(ep):
    if not ep.get("ban"):                # chỉ có URL → tra lại trong danh sách tập
        match = [e for e in get_episodes(ep["url"])
                 if any(v["url"] == ep["url"] for v in e["ban"])]
        if not match:
            raise RuntimeError("Không tìm thấy tập này trong danh sách.")
        ep = match[0]
    if any(v.get("wp") for v in ep["ban"]):
        return _wp_video_url(ep)
    return _next_video_url(ep)
