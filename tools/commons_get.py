# Download chosen Commons thumbnails and write credits.
# Usage: python -I commons_get.py <assets_dir> <search1.json> [search2.json...] -- "key=Title substring" ...
import json, os, sys, time, urllib.request, re

UA = {"User-Agent": "homebrew-asset-fetch/1.0 (personal project)"}
out_dir = sys.argv[1]
i = sys.argv.index("--")
pool = []
for f in sys.argv[2:i]:
    for res in json.load(open(f, encoding="utf-8")).values():
        pool += res
credits = []
for spec in sys.argv[i + 1:]:
    key, sub = spec.split("=", 1)
    m = next((x for x in pool if sub in x["title"]), None)
    if not m:
        print("not found", sub)
        continue
    dst = os.path.join(out_dir, key + ".jpg")
    for attempt in range(4):
        try:
            with urllib.request.urlopen(urllib.request.Request(m["thumb"], headers=UA), timeout=60) as r:
                open(dst, "wb").write(r.read())
            break
        except Exception as e:
            print("retry", key, e)
            time.sleep(4)
    artist = re.sub("<[^>]+>", "", m["artist"]).strip()
    credits.append(f"{key}: {m['title']} | {m['license']} | {artist}")
    print("ok", key)
    time.sleep(1.5)
with open(os.path.join(out_dir, "CREDITS.txt"), "a", encoding="utf-8") as fh:
    fh.write("\n".join(credits) + "\n")
