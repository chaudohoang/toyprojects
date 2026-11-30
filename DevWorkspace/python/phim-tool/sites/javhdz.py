"""javhdz (javhdz.sh, ...) — mỗi trang là một phim, không chia tập. Link video nằm
ngay trong trang: jwplayer(...).setup({sources: [{file: window.atob("<base64>")}]}),
giải ra là master playlist .m3u8 (480/720/1080p) trên tiktokcdn.top.

Hai điều cần biết khi tải (downloader lo cả hai):
- Playlist bị Cloudflare chặn (403) nếu thiếu Referer là trang javhdz → video có
  khoá "referer". Các đoạn video (tiktokcdn.com) thì không cần.
- Mỗi đoạn là một link .png: một ảnh PNG nhỏ đứng đầu, phía sau là MPEG-TS thật.
  downloader._strip_fake_header cắt phần ảnh đi."""
import base64
import re

from .common import episode, fetch, host, origin, video

NAME = "javhdz"
SLUG_HAS_ID = True          # .../ten-phim-4042.html → ten-phim


def matches(url):
    return "javhd" in host(url)


def movie_slug(page_url):
    m = re.search(r"/([^/?#]+?)(?:\.html?)?(?:[?#]|$)", page_url)
    return m.group(1) if m else "phim"


def get_episodes(page_url):
    return [episode("Full", (0, 1), page_url)]


def get_video_url(ep):
    page = ep["url"]
    html = fetch(page, origin(page) + "/")
    setup = re.search(r"sources\s*:\s*\[(.*?)\]", html, re.S)
    blobs = re.findall(r'atob\(\s*["\']([A-Za-z0-9+/=]+)["\']\s*\)', setup.group(1) if setup else html)
    urls = []
    for b in blobs:
        try:
            u = base64.b64decode(b).decode()
        except ValueError:
            continue
        if u.startswith("http") and u not in urls:
            urls.append(u)
    if not urls:
        raise RuntimeError("Không tìm thấy link video trong trang (có thể trang đã đổi cách giấu link).")
    return video(urls[0], referer=origin(page) + "/", them=urls[1:])
