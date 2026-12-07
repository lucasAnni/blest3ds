# Блестяшки 3DS: builds the glittery greeting cards from real Commons photos,
# the 3DS UI atlas, the cards list for C and JS, and the sounds.
# Usage: python -I tools/make_cards.py <project_dir> <site_dir>
import json, math, os, random, sys
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter, ImageFont

ROOT, SITE = sys.argv[1], sys.argv[2]
A = os.path.join(ROOT, "assets")
GFX = os.path.join(ROOT, "gfx")
UI = os.path.join(GFX, "ui")
SND = os.path.join(ROOT, "romfs", "snd")
SITE_CARDS = os.path.join(SITE, "cards")
for d in (GFX, UI, SND, SITE_CARDS):
    os.makedirs(d, exist_ok=True)
for d in (GFX, UI):
    for f in os.listdir(d):
        if os.path.isfile(os.path.join(d, f)): os.remove(os.path.join(d, f))
random.seed(8)
np.random.seed(8)
FONTS = r"C:\Windows\Fonts"


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


# key, photo crop focus (0..1 x, y), text placement, big line, small line, EN subtitle, accent colour
CARDS = [
    ("kitten", (0.5, 0.45), "bottom", "Доброе утро!", "Хорошего дня, котик!", "Good morning! Have a nice day, kitty!", (255, 190, 220)),
    ("coffee", (0.5, 0.5), "top", "С добрым утром!", "Кофеёк уже готов", "Good morning! Your coffee is ready", (255, 220, 170)),
    ("sunrise", (0.5, 0.5), "top", "Доброе утро!", "Пусть день будет светлым", "Good morning! May your day be bright", (255, 210, 150)),
    ("chamomile", (0.5, 0.5), "bottom", "Хорошего дня!", "Улыбнись, ты прекрасен!", "Have a nice day! Smile, you're wonderful!", (255, 255, 200)),
    ("puppy", (0.5, 0.4), "bottom", "С пятницей!", "Ура, выходные!", "Happy Friday! Hooray, the weekend!", (255, 220, 160)),
    ("lilac", (0.5, 0.5), "bottom", "Хороших выходных!", "Отдыхай и ни о чём не думай", "Have a great weekend! Relax, don't worry about a thing", (230, 200, 255)),
    ("tea", (0.5, 0.5), "top", "Хорошего вечера!", "Чайку с лимончиком?", "Have a nice evening! Some tea with lemon?", (255, 230, 150)),
    ("sunset", (0.5, 0.5), "top", "Добрый вечер!", "Пусть всё будет хорошо", "Good evening! May everything be fine", (255, 200, 150)),
    ("moon", (0.5, 0.5), "bottom", "Спокойной ночи!", "Сладких снов", "Good night! Sweet dreams", (200, 210, 255)),
    ("roses", (0.5, 0.5), "bottom", "С днём рождения!", "Счастья, здоровья, любви!", "Happy birthday! Happiness, health, love!", (255, 200, 210)),
    ("cake", (0.5, 0.45), "top", "С днём рождения!", "Пусть сбудутся все мечты", "Happy birthday! May all your dreams come true", (255, 220, 190)),
    ("tulips", (0.5, 0.5), "top", "С 8 Марта!", "Милые женщины, с праздником!", "Happy Women's Day! Dear ladies, congratulations!", (255, 210, 180)),
    ("tulips2", (0.5, 0.5), "bottom", "С праздником!", "Всего самого наилучшего", "Happy holiday! All the very best", (255, 200, 230)),
    ("roses2", (0.5, 0.5), "bottom", "Это тебе!", "Просто так, от души", "This is for you! Just because, from the heart", (255, 200, 200)),
    ("swans", (0.5, 0.5), "top", "С любовью!", "Ты моё солнышко", "With love! You are my sunshine", (255, 210, 230)),
    ("winter", (0.5, 0.5), "top", "С первым снегом!", "Одевайся теплее!", "Happy first snow! Dress warmly!", (220, 230, 255)),
    ("bullfinch", (0.5, 0.12), "bottom", "Хорошего зимнего дня!", "Снегири прилетели!", "Have a nice winter day! The bullfinches are here!", (255, 200, 190)),
    ("tree", (0.5, 0.5), "bottom", "С Новым годом!", "Счастья в новом году!", "Happy New Year! Happiness in the new year!", (255, 230, 160)),
    ("angel", (0.5, 0.5), "bottom", "С Рождеством!", "Ангела-хранителя тебе", "Merry Christmas! May your guardian angel keep you", (255, 230, 190)),
    ("church", (0.5, 0.5), "top", "Храни тебя Господь!", "Мира и добра твоему дому", "God bless you! Peace and kindness to your home", (255, 225, 180)),
    ("latte", (0.5, 0.5), "top", "Хорошего понедельника!", "Кофе в помощь", "Have a good Monday! Coffee will help", (255, 225, 190)),
    ("sunfield", (0.5, 0.5), "top", "Хорошего вторника!", "Пусть всё получается", "Have a nice Tuesday! May everything work out", (255, 240, 160)),
    ("toad", (0.5, 0.5), "top", "Это среда,", "мои чуваки!", "It is Wednesday, my dudes!", (200, 255, 170)),
    ("balloon_air", (0.5, 0.5), "bottom", "Хорошего четверга!", "Пятница уже близко!", "Have a nice Thursday! Friday is almost here!", (255, 220, 170)),
    ("waterfall", (0.5, 0.5), "top", "Хорошей субботы!", "Отдыхай от души", "Have a nice Saturday! Rest well", (210, 255, 220)),
    ("peonies", (0.5, 0.5), "bottom", "Доброго воскресенья!", "Тепла и уюта", "Have a lovely Sunday! Warmth and coziness", (255, 200, 225)),
    ("snowdrops", (0.5, 0.6), "top", "С первым днём весны!", "Весна пришла!", "Happy first day of spring! Spring is here!", (220, 255, 210)),
    ("strawberry", (0.5, 0.5), "top", "С первым днём лета!", "Ягодного настроения!", "Happy first day of summer! A berry good mood!", (255, 200, 200)),
    ("birch", (0.5, 0.5), "bottom", "С первым днём осени!", "Золотой осени тебе", "Happy first day of autumn! A golden autumn to you", (255, 230, 150)),
    ("leaves", (0.5, 0.5), "bottom", "Тёплой осени!", "Не грусти, всё будет", "Have a warm autumn! Don't be sad, it'll all work out", (255, 210, 170)),
    ("easter", (0.5, 0.5), "top", "Христос Воскресе!", "Со Светлой Пасхой!", "Christ is Risen! Happy Easter!", (255, 235, 180)),
    ("pancakes", (0.5, 0.5), "bottom", "С Масленицей!", "Блинов тебе да мёда!", "Happy Maslenitsa! Pancakes and honey for you!", (255, 220, 150)),
    ("apples", (0.5, 0.5), "top", "С Яблочным Спасом!", "Здоровья и достатка", "Happy Apple Feast! Health and prosperity", (255, 210, 190)),
    ("carnations", (0.5, 0.5), "bottom", "С Днём матери!", "Мамочка, люблю тебя!", "Happy Mother's Day! Mom, I love you!", (255, 200, 220)),
    ("rings", (0.5, 0.5), "top", "С годовщиной свадьбы!", "Любви на долгие годы", "Happy wedding anniversary! Love for many years", (255, 235, 200)),
    ("books", (0.5, 0.5), "top", "С Днём учителя!", "Спасибо за знания!", "Happy Teacher's Day! Thank you for the knowledge!", (255, 225, 180)),
    ("podstakannik", (0.5, 0.5), "top", "Выздоравливай!", "Чай с малиной и под одеяло", "Get well soon! Tea with raspberry jam and under the blanket", (255, 215, 180)),
    ("hydrangea", (0.5, 0.5), "bottom", "Спасибо тебе!", "Ты лучше всех", "Thank you! You're the best", (220, 225, 255)),
    ("dove", (0.5, 0.5), "bottom", "Мира и добра!", "Тишины и покоя твоему дому", "Peace and kindness! Quiet and calm to your home", (230, 240, 255)),
    ("sleepcat", (0.5, 0.5), "top", "Сладких снов!", "Спи, котик", "Sweet dreams! Sleep tight, kitty", (220, 210, 255)),
    ("ladybug", (0.5, 0.5), "bottom", "Хорошего настроения!", "Улыбнись!", "Have a good mood! Smile!", (255, 200, 190)),
    ("balloons", (0.5, 0.5), "bottom", "Поздравляю!", "Ты молодец!", "Congratulations! You did great!", (255, 240, 190)),
    ("sea", (0.5, 0.5), "top", "Цени каждый день!", "Жизнь прекрасна", "Cherish every day! Life is beautiful", (210, 240, 255)),
    ("butterfly", (0.5, 0.5), "bottom", "Пусть сбудется!", "Всё, что задумано", "May it come true! Everything you wish for", (255, 220, 200)),
    ("fireplace", (0.5, 0.5), "top", "Тёплого вечера!", "Согрейся душой", "Have a warm evening! Warm your soul", (255, 210, 150)),
    ("blueberries", (0.5, 0.5), "top", "Будь здоров!", "Витаминчиков тебе!", "Stay healthy! Some vitamins for you!", (220, 220, 255)),
    ("rooster", (0.5, 0.05), "bottom", "Привет из деревни!", "Ку-ка-ре-ку!", "Greetings from the village! Cock-a-doodle-doo!", (255, 225, 170)),
    ("teddy", (0.5, 0.4), "bottom", "Обнимаю!", "Крепко-крепко", "Hugs! Tight, tight hugs", (255, 210, 210)),
    ("rain", (0.5, 0.5), "top", "Скучаю по тебе", "Позвони маме", "I miss you. Call your mom", (210, 225, 255)),
    ("sunflower", (0.5, 0.5), "bottom", "Солнышка тебе!", "Даже если за окном хмуро", "Some sunshine for you! Even if it's gloomy outside", (255, 240, 150)),
]
W, H = 800, 480  # cards are made at 2x and scaled down for the 3DS top screen


def cover(im, size, focus):
    w, h = size
    s = max(w / im.width, h / im.height)
    im = im.resize((max(w, round(im.width * s)), max(h, round(im.height * s))), Image.LANCZOS)
    x = int((im.width - w) * focus[0])
    y = int((im.height - h) * focus[1])
    return im.crop((x, y, x + w, y + h))


def orton(im):  # the dreamy soft glow of every "good morning" card
    blur = im.filter(ImageFilter.GaussianBlur(10))
    blur = ImageEnhance.Brightness(blur).enhance(1.25)
    return Image.blend(im, ImageChops.screen(im, blur), 0.45)


def star(d, x, y, r, col):  # four-point twinkle
    d.polygon([(x, y - r), (x + r * 0.22, y - r * 0.22), (x + r, y), (x + r * 0.22, y + r * 0.22),
               (x, y + r), (x - r * 0.22, y + r * 0.22), (x - r, y), (x - r * 0.22, y - r * 0.22)], fill=col)


def glitter(size, n, region=None, big=0.04):
    lay = Image.new("RGBA", size, (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    w, h = size
    for _ in range(n):
        if region:
            x, y = region()
        else:
            x, y = random.uniform(0, w), random.uniform(0, h)
        c = random.choice([(255, 255, 255), (255, 240, 180), (255, 215, 120), (255, 200, 230)])
        if random.random() < big:
            star(d, x, y, random.uniform(6, 13), c + (255,))
        else:
            r = random.uniform(0.8, 2.2)
            d.ellipse((x - r, y - r, x + r, y + r), fill=c + (random.randint(150, 255),))
    return lay


def frame_region():  # glitter mostly along the edges and in the corners
    edge = random.choice(["t", "b", "l", "r", "c"])
    if edge == "t": return random.uniform(0, W), random.uniform(0, 40)
    if edge == "b": return random.uniform(0, W), random.uniform(H - 40, H)
    if edge == "l": return random.uniform(0, 40), random.uniform(0, H)
    if edge == "r": return random.uniform(W - 40, W), random.uniform(0, H)
    cx, cy = random.choice([(0, 0), (W, 0), (0, H), (W, H)])
    a, r = random.uniform(0, 6.3), abs(random.gauss(0, 70))
    return cx + math.cos(a) * r, cy + math.sin(a) * r


def gold_fill(size, top=(255, 250, 200), mid=(236, 176, 40), bot=(255, 228, 130)):
    w, h = size
    g = np.zeros((h, w, 3), np.float32)
    for y in range(h):
        t = y / max(1, h - 1)
        if t < 0.5:
            c = np.array(top) * (1 - t * 2) + np.array(mid) * t * 2
        else:
            c = np.array(mid) * (2 - t * 2) + np.array(bot) * (t * 2 - 1)
        g[y, :] = c
    g += np.random.randint(-25, 40, (h, w, 1))  # glitter grain inside the letters
    return Image.fromarray(np.clip(g, 0, 255).astype(np.uint8))


def fit_font(name, text, maxw, size):
    while size > 20:
        f = font(name, size)
        if f.getlength(text) <= maxw: return f
        size -= 2
    return font(name, size)


def text_layer(big, small, place, accent):
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    fb = fit_font("segoescb.ttf", big, W - 120, 84)
    fs = fit_font("segoescb.ttf", small, W - 160, 40)
    bw = fb.getlength(big)
    sw = fs.getlength(small)
    bh = fb.getbbox(big)[3]
    y0 = 40 if place == "top" else H - 100 - bh - 64
    bx, by = (W - bw) / 2, y0
    sx, sy = (W - sw) / 2, y0 + bh + 6
    # mask of the big line
    m = Image.new("L", (W, H), 0)
    ImageDraw.Draw(m).text((bx, by), big, font=fb, fill=255)
    # soft white glow + dark outline + gold glitter fill
    glow = m.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(9))
    lay.paste((255, 255, 240, 255), (0, 0), glow.point(lambda v: int(v * 0.85)))
    outline = m.filter(ImageFilter.MaxFilter(7))
    lay.paste((90, 40, 10, 255), (0, 0), outline)
    shadow = Image.new("L", (W, H), 0)
    shadow.paste(m, (4, 5))
    lay.paste((60, 20, 0, 255), (0, 0), shadow)
    lay.paste(gold_fill((W, H)), (0, 0), m)
    # highlight streak on the upper half of the letters
    hl = Image.new("L", (W, H), 0)
    ImageDraw.Draw(hl).rectangle((0, by, W, by + bh * 0.45), fill=90)
    lay.paste((255, 255, 255, 255), (0, 0), ImageChops.multiply(hl, m))
    # small line in the accent colour
    m2 = Image.new("L", (W, H), 0)
    ImageDraw.Draw(m2).text((sx, sy), small, font=fs, fill=255)
    lay.paste((80, 20, 40, 255), (0, 0), m2.filter(ImageFilter.MaxFilter(5)))
    lay.paste(accent + (255,), (0, 0), m2)
    # glitter on the letters
    tw = glitter((W, H), 260, lambda: (random.uniform(bx, bx + bw), random.uniform(by, by + bh)), big=0.06)
    lay.alpha_composite(Image.composite(tw, Image.new("RGBA", (W, H), (0, 0, 0, 0)), outline))
    return lay, (bx, by, bw, bh)


def photo_layer(key, focus):
    im = Image.open(os.path.join(A, key + ".jpg")).convert("RGB")
    im = cover(im, (W, H), focus)
    im = ImageEnhance.Color(im).enhance(1.3)
    im = ImageEnhance.Contrast(im).enhance(1.06)
    im = orton(im)
    # warm pink vignette
    y, x = np.mgrid[0:H, 0:W]
    r = np.sqrt(((x - W / 2) / (W / 2)) ** 2 + ((y - H / 2) / (H / 2)) ** 2)
    v = np.clip((r - 0.65) / 0.6, 0, 1)[..., None]
    arr = np.asarray(im, np.float32)
    arr = arr * (1 - v * 0.55) + np.array([255, 170, 200]) * v * 0.3
    im = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).convert("RGBA")
    # gold frame
    d = ImageDraw.Draw(im)
    for i, c in enumerate([(120, 70, 10), (255, 230, 140), (220, 160, 30), (255, 245, 190), (150, 90, 10)]):
        d.rectangle((i * 3, i * 3, W - 1 - i * 3, H - 1 - i * 3), outline=c + (255,), width=3)
    d.rectangle((24, 24, W - 25, H - 25), outline=(255, 240, 190, 200), width=2)
    for cx, cy in ((24, 24), (W - 25, 24), (24, H - 25), (W - 25, H - 25)):  # corner rosettes
        for k in range(8):
            a = k * math.pi / 4
            ex, ey = cx + math.cos(a) * 12, cy + math.sin(a) * 12
            d.ellipse((ex - 6, ey - 6, ex + 6, ey + 6), fill=(255, 215, 120, 255), outline=(140, 80, 10, 255))
        d.ellipse((cx - 7, cy - 7, cx + 7, cy + 7), fill=(255, 120, 160, 255), outline=(140, 40, 60, 255))
    im.alpha_composite(glitter((W, H), 900, frame_region, big=0.05))
    return im


def t3s(name, fmt, files, atlas=False):
    with open(os.path.join(GFX, name + ".t3s"), "w") as fh:
        fh.write(("--atlas " if atlas else "") + f"-f {fmt} -z auto\n")
        for f in files:
            fh.write(f + "\n")


thumbs = []
meta = []
for i, (key, focus, place, big, small, en, accent) in enumerate(CARDS):
    ph = photo_layer(key, focus)
    tl, box = text_layer(big, small, place, accent)
    full = ph.copy()
    full.alpha_composite(tl)
    full.convert("RGB").save(os.path.join(SITE_CARDS, f"{key}.jpg"), quality=88)
    # 3DS: photo (rgb565) and text (rgba8) at 400x240, padded into 512x256 by tex3ds
    ph.convert("RGB").resize((400, 240), Image.LANCZOS).save(os.path.join(GFX, f"c{i}p.png"))
    tl.resize((400, 240), Image.LANCZOS).save(os.path.join(GFX, f"c{i}t.png"))
    t3s(f"c{i}p", "rgb565", [f"c{i}p.png"])
    t3s(f"c{i}t", "rgba8", [f"c{i}t.png"])
    th = full.convert("RGB").resize((60, 36), Image.LANCZOS)
    th.save(os.path.join(UI, f"th{i:02d}.png"))
    meta.append({"key": key, "ru": f"{big} {small}", "en": en})
    print("card", i, key)

# ------------------------------------------------------------------ UI atlas
ui_names = []


def ui(name, im):
    im.save(os.path.join(UI, name + ".png"))
    ui_names.append(name)


for i in range(len(CARDS)):
    ui_names.append(f"th{i:02d}")

# bottom screen background: pink satin with little hearts
bg = Image.new("RGB", (320, 240))
arr = np.zeros((240, 320, 3), np.float32)
yy = np.linspace(0, 1, 240)[:, None]
arr[..., 0] = 250 - 30 * yy
arr[..., 1] = 196 - 50 * yy
arr[..., 2] = 220 - 30 * yy
arr += (np.sin(np.linspace(0, 30, 320))[None, :] * 6)[..., None]
bg = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).convert("RGBA")
d = ImageDraw.Draw(bg)


def heart(d, x, y, s, col):
    d.ellipse((x - s, y - s * 0.6, x, y + s * 0.4), fill=col)
    d.ellipse((x, y - s * 0.6, x + s, y + s * 0.4), fill=col)
    d.polygon([(x - s, y), (x + s, y), (x, y + s * 1.1)], fill=col)


for _ in range(26):
    heart(d, random.uniform(0, 320), random.uniform(0, 240), random.uniform(4, 9), (255, 255, 255, 70))
bg.alpha_composite(glitter((320, 240), 220, big=0.03))
d = ImageDraw.Draw(bg)
d.rectangle((0, 0, 319, 25), fill=(170, 40, 90, 255))
d.line((0, 25, 319, 25), fill=(255, 220, 120, 255), width=2)
ui("bg_bottom", bg.convert("RGB"))

# buttons
def button(name, text, w, h, col, tcol=(255, 255, 255), fs=15):
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((1, 2, w - 1, h - 1), 10, fill=(80, 20, 40, 160))
    d.rounded_rectangle((0, 0, w - 2, h - 3), 10, fill=col, outline=(255, 230, 140), width=2)
    d.rounded_rectangle((4, 3, w - 6, h // 2 - 1), 7, fill=tuple(min(255, c + 40) for c in col))
    f = font("arialbd.ttf", fs)
    tw = d.textlength(text, font=f)
    d.text(((w - 2 - tw) / 2, (h - 3 - fs) / 2 - 1), text, font=f, fill=(60, 10, 30))
    d.text(((w - 2 - tw) / 2 - 1, (h - 3 - fs) / 2 - 2), text, font=f, fill=tcol)
    ui(name, im)


button("btn_send_ru", "ОТПРАВИТЬ", 140, 34, (220, 50, 110))
button("btn_send_en", "SEND", 140, 34, (220, 50, 110))
button("btn_sub_on", "EN: ON", 80, 34, (120, 90, 200), fs=13)
button("btn_sub_off", "EN: OFF", 80, 34, (150, 130, 170), fs=13)
button("btn_music_on", "♪ ON", 80, 34, (60, 150, 120), fs=13)
button("btn_music_off", "♪ OFF", 80, 34, (140, 160, 150), fs=13)

# selection frame and a twinkle sprite
sel = Image.new("RGBA", (66, 42), (0, 0, 0, 0))
d = ImageDraw.Draw(sel)
d.rectangle((0, 0, 65, 41), outline=(255, 240, 120, 255), width=3)
d.rectangle((3, 3, 62, 38), outline=(255, 80, 150, 255), width=1)
ui("sel", sel)
tw = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
d = ImageDraw.Draw(tw)
for r, a in ((15, 90), (10, 170), (6, 255)):
    star(d, 16, 16, r, (255, 255, 255, a))
tw = tw.filter(ImageFilter.GaussianBlur(0.6))
ui("twinkle", tw)

# splash for the top screen: big glitter title over the roses
sp = photo_layer("roses2", (0.5, 0.5))
for lang, (t1, t2) in (("ru", ("Блестяшки", "открытки для всех на 3DS")), ("en", ("Blestyashki", "glitter greetings for everyone"))):
    s = sp.copy()
    tl, _ = text_layer(t1, t2, "top", (255, 240, 250))
    s.alpha_composite(tl)
    ui("splash_" + lang, s.convert("RGB").resize((400, 240), Image.LANCZOS))

# ---- send animation: envelope, flap, wax seal, hearts
envW, envH = 150, 96
eb = Image.new("RGBA", (envW, envH), (0, 0, 0, 0))
d = ImageDraw.Draw(eb)
d.rounded_rectangle((0, 0, envW - 1, envH - 1), 6, fill=(236, 150, 180, 255), outline=(170, 60, 100, 255), width=2)
ui("env_back", eb)
ef = Image.new("RGBA", (envW, envH), (0, 0, 0, 0))
d = ImageDraw.Draw(ef)
d.polygon([(0, envH - 1), (envW // 2, envH // 2 - 4), (envW - 1, envH - 1)], fill=(255, 190, 215, 255), outline=(170, 60, 100, 255))
d.polygon([(0, 0), (envW // 2, envH // 2 + 6), (0, envH - 1)], fill=(250, 175, 205, 255), outline=(170, 60, 100, 255))
d.polygon([(envW - 1, 0), (envW // 2, envH // 2 + 6), (envW - 1, envH - 1)], fill=(250, 175, 205, 255), outline=(170, 60, 100, 255))
for _ in range(30):
    x, y = random.uniform(4, envW - 4), random.uniform(envH * 0.55, envH - 4)
    d.ellipse((x - 1, y - 1, x + 1, y + 1), fill=(255, 255, 255, 200))
ui("env_front", ef)
fl = Image.new("RGBA", (envW, envH // 2 + 10), (0, 0, 0, 0))
d = ImageDraw.Draw(fl)
d.polygon([(0, 0), (envW - 1, 0), (envW // 2, envH // 2 + 8)], fill=(255, 205, 225, 255), outline=(170, 60, 100, 255))
d.line((6, 3, envW - 7, 3), fill=(255, 235, 170, 255), width=2)
ui("env_flap", fl)
se = Image.new("RGBA", (40, 40), (0, 0, 0, 0))
d = ImageDraw.Draw(se)
for k in range(12):
    a = k * math.pi / 6
    d.ellipse((20 + math.cos(a) * 14 - 6, 20 + math.sin(a) * 14 - 6, 20 + math.cos(a) * 14 + 6, 20 + math.sin(a) * 14 + 6), fill=(170, 20, 40, 255))
d.ellipse((5, 5, 35, 35), fill=(190, 30, 50, 255))
heart(d, 20, 18, 9, (240, 90, 110, 255))
d.ellipse((10, 9, 16, 13), fill=(255, 170, 170, 160))
ui("seal", se)
for name, col in (("heart_pink", (255, 110, 170, 255)), ("heart_red", (230, 30, 60, 255)), ("heart_gold", (255, 210, 90, 255))):
    hi = Image.new("RGBA", (24, 24), (0, 0, 0, 0))
    d = ImageDraw.Draw(hi)
    heart(d, 12, 10, 9, col)
    d.ellipse((6, 5, 10, 8), fill=(255, 255, 255, 170))
    ui(name, hi)

t3s("ui", "rgba8", [f"ui/{n}.png" for n in ui_names], atlas=True)

# icon
ic = photo_layer("kitten", (0.5, 0.45)).convert("RGB").resize((48, 48), Image.LANCZOS)
ic.save(os.path.join(ROOT, "icon.png"))

# lists for C and the website
with open(os.path.join(ROOT, "source", "cards.h"), "w", encoding="utf-8") as fh:
    fh.write("// generated by tools/make_cards.py\n#pragma once\n")
    fh.write(f"#define NCARDS {len(CARDS)}\n")
    fh.write("static const char *const CARD_KEY[NCARDS] = {" + ", ".join(f'"{m["key"]}"' for m in meta) + "};\n")
    fh.write("static const char *const CARD_EN[NCARDS] = {\n" + "".join(f'\t"{m["en"]}",\n' for m in meta) + "};\n")
with open(os.path.join(SITE, "cards.js"), "w", encoding="utf-8") as fh:
    fh.write("// generated by tools/make_cards.py: card id -> picture and English subtitle\n")
    fh.write("window.CARDS = " + json.dumps(meta, ensure_ascii=False, indent=1) + ";\n")

# ------------------------------------------------------------------ sounds (PCM16 mono, 22050 Hz)
SR = 22050


def save(name, x):
    x = np.clip(x, -1, 1)
    (x * 30000).astype("<i2").tofile(os.path.join(SND, name + ".raw"))


def bell(f, dur, amp=0.5):  # music box tine
    t = np.arange(int(SR * dur)) / SR
    env = np.exp(-t * 5.5) * np.minimum(1, t * 400)
    return amp * env * (np.sin(2 * np.pi * f * t) + 0.35 * np.sin(2 * np.pi * f * 3.01 * t) * np.exp(-t * 9) + 0.15 * np.sin(2 * np.pi * f * 5.4 * t) * np.exp(-t * 20))


def note(n):  # midi -> Hz
    return 440 * 2 ** ((n - 69) / 12)


# original little waltz for a music box (3/4, 4 bars x 4)
beat = 0.32
MEL = [76, 79, 84, 83, 79, 76, 74, 77, 81, 79, 77, 74, 72, 76, 79, 77, 76, 72, 71, 74, 79, 77, 74, 71,
       76, 79, 84, 83, 79, 76, 77, 81, 86, 84, 81, 77, 79, 76, 72, 74, 71, 67, 72, 76, 79, 84, 0, 0]
BASS = [48, 55, 52, 53, 57, 53, 48, 55, 52, 43, 50, 47, 48, 55, 52, 53, 57, 53, 43, 47, 50, 48, 52, 55]
total = int(SR * beat * len(MEL)) + SR
mus = np.zeros(total)
for i, n in enumerate(MEL):
    if n:
        s = int(SR * beat * i)
        b = bell(note(n), 1.2, 0.32)
        mus[s:s + len(b)] += b[:len(mus) - s]
for i, n in enumerate(BASS):
    s = int(SR * beat * 2 * i)
    b = bell(note(n + 12), 1.4, 0.18)
    mus[s:s + len(b)] += b[:len(mus) - s]
loop_len = int(SR * beat * len(MEL))
mus[:SR] += mus[loop_len:loop_len + SR]  # fold the tail into the start so it loops cleanly
save("music", mus[:loop_len] * 0.8)

sp = np.zeros(int(SR * 0.7))
for k, n in enumerate([88, 91, 96, 100]):
    b = bell(note(n), 0.5, 0.25)
    s = int(SR * 0.05 * k)
    sp[s:s + len(b)] += b[:len(sp) - s]
save("sparkle", sp)

t = np.arange(int(SR * 1.1)) / SR
sweep = np.sin(2 * np.pi * np.cumsum(500 + 1800 * t) / SR) * np.exp(-((t - 0.3) ** 2) / 0.03) * 0.25
noise = np.random.randn(len(t)) * np.exp(-((t - 0.25) ** 2) / 0.02) * 0.12
snd = sweep + noise
for k, n in enumerate([84, 88, 91, 96]):
    b = bell(note(n), 0.6, 0.3)
    s = int(SR * (0.45 + 0.08 * k))
    snd[s:s + len(b)] += b[:len(snd) - s]
save("send", snd)
save("tick", bell(note(96), 0.12, 0.25))
print("ui:", len(ui_names), "sounds ok")

# ------------------------------------------------------------------ website: animated glitter overlay (tiles over the cards)
frames = []
TWX, TWY = 200, 120
pts = [(random.uniform(0, TWX), random.uniform(0, TWY), random.random() * 6.28) for _ in range(46)]
for fi in range(6):
    im = Image.new("RGBA", (TWX, TWY), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for x, y, ph in pts:
        a = math.sin(ph + fi * 2 * math.pi / 6)
        if a > 0.55:
            star(d, x, y, 2 + 5 * a, (255, 255, 230, 255))
        elif a > 0.1:
            d.ellipse((x - 1, y - 1, x + 1, y + 1), fill=(255, 240, 180, 255))
    frames.append(im)
os.makedirs(os.path.join(SITE, "img"), exist_ok=True)
frames[0].save(os.path.join(SITE, "img", "glitter.gif"), save_all=True, append_images=frames[1:], duration=110, loop=0,
               transparency=0, disposal=2)
with open(os.path.join(SITE, "cards", "credits.txt"), "w", encoding="utf-8") as fh:
    fh.write(open(os.path.join(A, "CREDITS.txt"), encoding="utf-8").read())
print("site glitter ok")
