"""phim.nguonc.com — danh sách tập lấy từ API nguonc, video lấy từ kkphim.

API nguonc (/api/film/<tên>) chỉ có link trình phát nhúng (embed*.streamc.xyz), không
có m3u8. Trình phát đó nằm sau lớp chặn bot của Cloudflare (403 "Sorry, you have been
blocked" cả với tool lẫn trình duyệt trong app), nên tool không đọc được video bên
trong và cũng không lách lớp chặn đó. Tên phim trên nguonc thường trùng tên trên
kkphim, nên video thật lấy qua kkphim (Lồng tiếng → Thuyết minh → Vietsub, có dự
phòng). Tập nào kkphim không có thì trả link trình phát: mở xem được, không tải được."""
import json
import re

from . import kkphim
from .common import episode, fetch, host, origin, video

NAME = "nguonc"
API = "https://phim.nguonc.com/api/film/{slug}"


def matches(url):
    return "nguonc" in host(url)


def _slug(url):
    m = re.search(r"/(?:api/film|phim|xem-phim)/([^/?#]+)", url)
    if not m:
        raise RuntimeError("Link nguonc phải có dạng .../phim/<tên-phim>.")
    return m.group(1)


def get_episodes(page_url):
    slug = _slug(page_url)
    movie = json.loads(fetch(API.format(slug=slug), timeout=20)).get("movie") or {}
    found = {}                                  # key -> [(tên bản, link embed)]
    for sv in movie.get("episodes") or []:
        server = re.sub(r"\s*#\d+$", "", sv.get("server_name") or "").strip()
        for e in sv.get("items") or []:
            name = str(e.get("name") or e.get("slug") or "").strip()
            num = re.search(r"\d+", name)
            key = int(num.group(0)) if num else name.lower() or "full"
            found.setdefault(key, []).append((server, e.get("embed") or ""))
    if not found:
        raise RuntimeError("Không tìm thấy danh sách tập trên nguonc.")
    base = f"{origin(page_url)}/phim/{slug}"
    result = []
    for key, vers in found.items():
        vers.sort(key=lambda v: kkphim.rank(v[0]))
        so = (0, key) if isinstance(key, int) else (1, 0)
        tap = str(key) if isinstance(key, int) else "Full"
        result.append(episode(tap, so, vers[0][1] or base, server=vers[0][0],
                              slug=slug, num=key if isinstance(key, int) else None,
                              embeds=vers))
    result.sort(key=lambda e: e["so"])
    return result


def get_video_url(ep):
    if "embeds" not in ep:                      # tập cũ trong hàng đợi: tra lại
        match = [e for e in get_episodes(ep["url"]) if e["tap"] == ep.get("tap")]
        if match:
            ep = match[0]
    slug, num = ep.get("slug") or _slug(ep["url"]), ep.get("num")
    if num is None and kkphim.episodes(slug):  # phim lẻ: kkphim gọi là tập "Full"/1
        num = kkphim.episodes(slug)[0][1]
    try:
        return kkphim.best_video(slug, num, [])
    except RuntimeError:
        pass
    embeds = [link for _name, link in ep.get("embeds") or [] if link]
    if embeds:
        return video(embeds[0], "embed", ban=(ep.get("embeds") or [("",)])[0][0])
    raise RuntimeError("Tập này không có video trên nguonc lẫn kkphim.")
