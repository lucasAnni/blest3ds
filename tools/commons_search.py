# Search Wikimedia Commons and list candidate images with licenses.
# Usage: python -I commons_search.py <out.json> "query1" "query2" ...
import json, sys, time, urllib.parse, urllib.request

UA = {"User-Agent": "homebrew-asset-fetch/1.0 (personal project)"}
out = {}
for q in sys.argv[2:]:
    params = {
        "action": "query", "format": "json", "generator": "search", "gsrnamespace": "6",
        "gsrsearch": q + " filetype:bitmap", "gsrlimit": "8", "prop": "imageinfo",
        "iiprop": "url|extmetadata|size", "iiurlwidth": "512",
    }
    url = "https://commons.wikimedia.org/w/api.php?" + urllib.parse.urlencode(params)
    for attempt in range(3):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=30) as r:
                data = json.load(r)
            break
        except Exception as e:
            print("retry", q, e)
            time.sleep(3)
    else:
        continue
    res = []
    for p in (data.get("query", {}).get("pages", {}) or {}).values():
        ii = p["imageinfo"][0]
        md = ii.get("extmetadata", {})
        res.append({
            "title": p["title"], "thumb": ii.get("thumburl"), "w": ii["width"], "h": ii["height"],
            "license": md.get("LicenseShortName", {}).get("value", ""),
            "artist": md.get("Artist", {}).get("value", "")[:120],
        })
    out[q] = res
    time.sleep(1.5)
json.dump(out, open(sys.argv[1], "w", encoding="utf-8"), ensure_ascii=False, indent=1)
for q, r in out.items():
    print("==", q)
    for x in r:
        print("  ", x["license"], "|", x["title"][:90])
