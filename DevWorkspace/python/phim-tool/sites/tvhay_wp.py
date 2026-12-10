"""tvhay.cam (WordPress, theme "get-movie-seon", từ 12/2026) — khác hẳn tvhay.buzz cũ.

- Link phim: /<tên>-<mã số>/ (vd /dong-tien-co-toi-166660/), không có /phim/ hay /xem/.
- Mỗi bản (Vietsub / Thuyết minh / Lồng tiếng) là một .episodes-grid riêng (data-server),
  tập là link /<tên>-<mã>/tap-<số>-<bản>/ (có thể thêm -<4 hex> cuối).
- Trang tập để link m3u8 trong data-all-servers (m3u8_url), đã làm rối: base64url rồi
  XOR với khoá seonObf.k nằm ngay trong trang (main.js: window.seonObfDecode).
- Video thật ở kkphim; tên phim bỏ "-<mã số>" chính là slug kkphim, nên vẫn tra kkphim
  để lấy bản dự phòng như tvhay cũ."""
import base64
import html as htmllib
import json
import re
from urllib.parse import urlsplit

from . import kkphim
from .common import episode, fetch, host, origin

NAME = "tvhay (mới)"
SLUG_HAS_ID = True      # bỏ "-<mã số>" cuối khi đặt tên thư mục

_FILM = re.compile(r"^/([a-z0-9-]+-\d+)/?(?:tap-[^/]*/?)?$")
_EP = re.compile(r"/tap-(\d+|full)(?:-(vietsub|long-tieng|thuyet-minh))?(?:-[a-f0-9]{4})?/?$")
_BAN = {"vietsub": "Vietsub", "thuyet-minh": "Thuyết minh", "long-tieng": "Lồng tiếng"}


def matches(url):
    h = host(url)
    return ("tvhay" in h or "tvphim" in h) and bool(_FILM.match(urlsplit(url).path))


def movie_slug(page_url):
    m = _FILM.match(urlsplit(page_url).path)
    return m.group(1) if m else "phim"


def _film_url(page_url):
    return f"{origin(page_url)}/{movie_slug(page_url)}/"


def get_episodes(page_url):
    film = _film_url(page_url)
    html = fetch(film)
    tabs = {n: htmllib.unescape(t).strip() for n, t in re.findall(
        r'class="server-tab[^"]*"\s+data-server="(\d+)">\s*([^<]+?)\s*</button>', html)}
    grids = re.split(r'class="episodes-grid"', html)[1:]
    result = []
    for blk in grids:
        n = re.search(r'data-server="(\d+)"', blk)
        order = int(n.group(1)) if n else 0
        for href, label in re.findall(
                r'<a href="([^"]+)"\s*class="episode-item[^"]*"[^>]*>\s*([^<]+?)\s*</a>', blk):
            m = _EP.search(href)
            if not m:
                continue
            server = _BAN.get(m.group(2) or "") or tabs.get(str(order), "").title() \
                or f"Server {order + 1}"
            num = int(m.group(1)) if m.group(1).isdigit() else 0
            tap = label.replace("Tập", "").strip() or m.group(1)
            if len(grids) > 1:
                tap = f"{tap} ({server})"
            result.append(episode(tap, (order, num), href, server=server, num=num))
    if not result:
        raise RuntimeError("Không tìm thấy danh sách tập trên trang này.")
    result.sort(key=lambda e: e["so"])
    return result


def _decode(enc, key):
    """window.seonObfDecode: chuỗi đã là link thì giữ nguyên, không thì base64url + XOR."""
    if not enc or "/" in enc or "." in enc or not key:
        return enc
    s = enc.replace("-", "+").replace("_", "/")
    s += "=" * (-len(s) % 4)
    raw = base64.b64decode(s)
    k = key.encode()
    return bytes(c ^ k[i % len(k)] for i, c in enumerate(raw)).decode("utf-8", "replace")


def _own_links(html):
    """[(tên bản, link m3u8)] trang tập tự có."""
    km = re.search(r'var\s+seonObf\s*=\s*(\{[^;]*\})', html)
    key = json.loads(km.group(1)).get("k", "") if km else ""
    own = []
    m = re.search(r"data-all-servers='([^']*)'", html)
    if m:
        try:
            for s in json.loads(htmllib.unescape(m.group(1))):
                link = _decode(s.get("m3u8_url") or "", key)
                if link.startswith("http"):
                    own.append((s.get("server_name", ""), link))
        except ValueError:
            pass
    if not own:
        m = re.search(r'id="video-player-m3u8"[^>]*?data-src="([^"]+)"', html, re.S)
        if m:
            link = _decode(htmllib.unescape(m.group(1)), key)
            if link.startswith("http"):
                own.append(("", link))
    return own


def get_video_url(ep):
    """Như tvhay cũ: Lồng tiếng → Thuyết minh → Vietsub, bản kế tiếp làm dự phòng."""
    own = _own_links(fetch(ep["url"]))
    if not own:
        raise RuntimeError("Không tìm thấy link video trong trang tập.")
    own = [(name or ep.get("server", ""), link) for name, link in own]
    kk_slug = re.sub(r"-\d+$", "", movie_slug(ep["url"]))
    return kkphim.best_video(kk_slug, ep.get("num"), own)
