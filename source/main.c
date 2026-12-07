// Блестяшки 3DS — открытки «Доброе утро!» с блёстками. Отправляешь кому-нибудь по имени,
// и открытка появляется на candles3ds.github.io во вкладке «Открытки».
#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "cards.h"
#include "net.h"
#include "ui.h"

#define SAVE_DIR "sdmc:/3ds/blest3ds"
#define SAVE_FILE SAVE_DIR "/settings.txt"
#define TR(ru, en) (lang ? (en) : (ru))

static int lang;            // 0 ru, 1 en (UI only: the cards themselves are always Russian)
static bool subs, music = true;
static int sentHere;        // cards sent from this console
static int cur;             // selected card
static float timeSec;

static C2D_SpriteSheet ui;
static C2D_SpriteSheet cardP, cardT; // photo and text layers of the current card
static int loadedCard = -1;
static C2D_TextBuf tbuf;

static char toast[160];
static float toastT;
// flick to send: grab the selected card with the stylus and throw it upward
static bool dragOn;
static float dragX, dragY, dragVY, dragT;
static float backT;               // card springing back after a weak throw
static float backX, backY;

static float animT = -1;         // the send animation clock, -1 = not playing
#define ANIM_LEN 4.6f
static char flyName[64];
static bool stamped, burst;

// ------------------------------------------------------------------ particles (hearts and twinkles)
#define NP 180
typedef struct { float x, y, vx, vy, t, life, rot, vr, sc, grav; int img; } Particle;
static Particle parts[NP];

static void emit(float x, float y, float vx, float vy, float life, float sc, int img, float grav)
{
	for (int i = 0; i < NP; i++)
		if (parts[i].t >= parts[i].life) {
			parts[i] = (Particle){ x, y, vx, vy, 0, life, (rand() % 628) / 100.0f, ((rand() % 200) - 100) / 40.0f, sc, grav, img };
			return;
		}
}

static float frand(float a, float b) { return a + (b - a) * (rand() % 1000) / 1000.0f; }
static float splashT = 3.0f;
static bool waitingResult;

// ------------------------------------------------------------------ twinkles
#define NTW 40
typedef struct { float x, y, t, life, size; } Twinkle;
static Twinkle tw[NTW];

static void spawnTwinkle(Twinkle *s)
{
	if (rand() % 3 == 0) { // on the frame
		int e = rand() % 4;
		s->x = e < 2 ? rand() % 400 : (e == 2 ? 6 + rand() % 10 : 384 + rand() % 10);
		s->y = e >= 2 ? rand() % 240 : (e == 0 ? 6 + rand() % 10 : 224 + rand() % 10);
	} else { // anywhere, mostly around the text
		s->x = 20 + rand() % 360;
		s->y = 10 + rand() % 220;
	}
	s->life = 0.6f + (rand() % 100) / 100.0f;
	s->t = 0;
	s->size = 0.35f + (rand() % 60) / 100.0f;
}

// ------------------------------------------------------------------ audio
enum { CH_MUSIC = 0, CH_FX = 1 };
static ndspWaveBuf musicBuf, sparkleBuf, sendBuf, tickBuf;
static bool audioOk;

static bool loadRaw(const char *path, ndspWaveBuf *b)
{
	FILE *f = fopen(path, "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	void *d = linearAlloc(n);
	if (!d) { fclose(f); return false; }
	fread(d, 1, n, f);
	fclose(f);
	DSP_FlushDataCache(d, n);
	memset(b, 0, sizeof *b);
	b->data_vaddr = d;
	b->nsamples = n / 2;
	return true;
}

static void audioInit(void)
{
	if (R_FAILED(ndspInit())) return; // no dspfirm.cdc: live without sound
	audioOk = true;
	ndspSetOutputMode(NDSP_OUTPUT_MONO);
	for (int ch = 0; ch < 2; ch++) {
		ndspChnReset(ch);
		ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
		ndspChnSetRate(ch, 22050);
		ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
		float mix[12] = { ch == CH_MUSIC ? 0.6f : 0.9f, ch == CH_MUSIC ? 0.6f : 0.9f };
		ndspChnSetMix(ch, mix);
	}
	if (loadRaw("romfs:/snd/music.raw", &musicBuf)) musicBuf.looping = true;
	loadRaw("romfs:/snd/sparkle.raw", &sparkleBuf);
	loadRaw("romfs:/snd/send.raw", &sendBuf);
	loadRaw("romfs:/snd/tick.raw", &tickBuf);
}

static void setMusic(bool on)
{
	if (!audioOk || !musicBuf.data_vaddr) return;
	ndspChnWaveBufClear(CH_MUSIC);
	if (on) {
		musicBuf.status = NDSP_WBUF_FREE;
		ndspChnWaveBufAdd(CH_MUSIC, &musicBuf);
	}
}

static void sfx(ndspWaveBuf *b)
{
	if (!audioOk || !b->data_vaddr) return;
	ndspChnWaveBufClear(CH_FX);
	b->status = NDSP_WBUF_FREE;
	ndspChnWaveBufAdd(CH_FX, b);
}

// ------------------------------------------------------------------ save
static void save(void)
{
	mkdir("sdmc:/3ds", 0777);
	mkdir(SAVE_DIR, 0777);
	FILE *f = fopen(SAVE_FILE, "w");
	if (!f) return;
	fprintf(f, "subs %d\nmusic %d\nsent %d\ncard %d\n", subs, music, sentHere, cur);
	fclose(f);
}

static void load(void)
{
	FILE *f = fopen(SAVE_FILE, "r");
	if (!f) return;
	int s = subs, m = music, n = 0, c = 0;
	char line[64];
	while (fgets(line, sizeof line, f)) {
		sscanf(line, "subs %d", &s);
		sscanf(line, "music %d", &m);
		sscanf(line, "sent %d", &n);
		sscanf(line, "card %d", &c);
	}
	fclose(f);
	subs = s;
	music = m;
	sentHere = n;
	cur = (c >= 0 && c < NCARDS) ? c : 0;
}

// ------------------------------------------------------------------ cards
static void loadCard(int i)
{
	if (i == loadedCard) return;
	if (cardP) C2D_SpriteSheetFree(cardP);
	if (cardT) C2D_SpriteSheetFree(cardT);
	char path[64];
	snprintf(path, sizeof path, "romfs:/gfx/c%dp.t3x", i);
	cardP = C2D_SpriteSheetLoad(path);
	snprintf(path, sizeof path, "romfs:/gfx/c%dt.t3x", i);
	cardT = C2D_SpriteSheetLoad(path);
	loadedCard = i;
	for (int k = 0; k < NTW; k++) {
		spawnTwinkle(&tw[k]);
		tw[k].t = -(rand() % 100) / 100.0f; // stagger
	}
}

static void selectCard(int i)
{
	i = (i + NCARDS) % NCARDS;
	if (i == cur) return;
	cur = i;
	sfx(&tickBuf);
}

static bool askText(char *out, size_t n, const char *hint, bool optional)
{
	SwkbdState kb;
	swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, 30);
	swkbdSetHintText(&kb, hint);
	swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, TR("Отмена", "Cancel"), false);
	swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, optional ? TR("Готово", "Done") : TR("Дальше", "Next"), true);
	swkbdSetValidation(&kb, optional ? SWKBD_ANYTHING : SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
	char buf[96] = "";
	if (swkbdInputText(&kb, buf, sizeof buf) != SWKBD_BUTTON_RIGHT) return false;
	// trim
	char *s = buf;
	while (*s == ' ') s++;
	size_t len = strlen(s);
	while (len && s[len - 1] == ' ') s[--len] = 0;
	snprintf(out, n, "%s", s);
	return true;
}

static void showToast(const char *s)
{
	snprintf(toast, sizeof toast, "%s", s);
	toastT = 3.5f;
}

static void sendCard(void)
{
	if (animT >= 0) return;
	char name[64], from[64];
	if (!askText(name, sizeof name, TR("Кому открытка? (имя)", "Who is the card for? (name)"), false) || !name[0]) return;
	if (!askText(from, sizeof from, TR("От кого? (можно оставить пустым)", "From whom? (can be empty)"), true)) return;
	snprintf(flyName, sizeof flyName, "%s", name);
	animT = 0;
	stamped = burst = false;
	sentHere++;
	save();
	if (netEnabled()) {
		netSendCard(cur, name, from, lang);
		waitingResult = true;
		showToast(TR("Открытка летит...", "The card is flying..."));
	} else
		showToast(TR("Нет интернета: открытка улетела в никуда", "No internet: the card flew into the void"));
}

// ------------------------------------------------------------------ drawing helpers
static void text(const char *s, float x, float y, float sc, u32 col, u32 flags, float wrap)
{
	C2D_Text t;
	C2D_TextParse(&t, tbuf, s);
	C2D_TextOptimize(&t);
	if (flags & C2D_WordWrap) C2D_DrawText(&t, flags | C2D_WithColor, x, y, 0.9f, sc, sc, col, wrap);
	else C2D_DrawText(&t, flags | C2D_WithColor, x, y, 0.9f, sc, sc, col);
}

static void outlined(const char *s, float x, float y, float sc, u32 col, u32 flags, float wrap) // movie subtitles
{
	static const float O[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } };
	for (int i = 0; i < 8; i++) text(s, x + O[i][0] * 1.2f, y + O[i][1] * 1.2f, sc, C2D_Color32(0, 0, 0, 255), flags, wrap);
	text(s, x, y, sc, col, flags, wrap);
}

static void uiImg(int idx, float x, float y, float sx, float sy)
{
	if (ui) C2D_DrawImageAt(C2D_SpriteSheetGetImage(ui, idx), x, y, 0.5f, NULL, sx, sy);
}

static float easeOut(float t) { t = fminf(fmaxf(t, 0), 1); return 1 - (1 - t) * (1 - t) * (1 - t); }
static float easeIn(float t) { t = fminf(fmaxf(t, 0), 1); return t * t; }

// one part of the envelope, placed relative to the envelope's top-left and rotated with it
static void envPart(int idx, float ox, float oy, float w, float h, float cx, float cy, float s, float ang, float depth, u8 a)
{
	C2D_ImageTint t;
	C2D_AlphaImageTint(&t, a / 255.0f);
	C2D_DrawParams dp = { { cx, cy, w * s, h * s }, { (75 - ox) * s, (48 - oy) * s }, depth, ang };
	C2D_DrawImage(C2D_SpriteSheetGetImage(ui, idx), &dp, &t);
}

#define ENV_W 150
#define ENV_H 96
static void drawSendAnim(float iod)
{
	float t = animT;
	float cx = 200, cy = 128, es = 1, ang = 0;
	u8 envA = (u8)(255 * easeOut(t / 0.5f));
	// phase D: the closed envelope hops and flies off to the top right
	if (t > 1.45f) {
		float f = easeIn((t - 1.6f) / 1.1f);
		float hop = t < 1.6f ? sinf((t - 1.45f) / 0.15f * (float)M_PI) * 6 : 0;
		cx = 200 + 300 * f + sinf(f * 9) * 10 * (1 - f);
		cy = 128 + hop - 230 * f + sinf(f * 3.14f) * -40;
		ang = -0.5f * f + sinf(f * 12) * 0.08f;
		es = 1 - 0.55f * f;
	}
	bool flying = t > 1.45f;
	if (cx < 520 && t < 2.8f) {
		float ex = cx + iod * 4;
		envPart(ui_env_back_idx, 0, 0, ENV_W, ENV_H, ex, cy, es, ang, 0.30f, envA);
		// flap: opens upward behind the card, closes over it at 0.75..1.05
		float fs = t < 0.75f ? -1 : t < 1.05f ? -1 + 2 * easeOut((t - 0.75f) / 0.3f) : 1;
		if (fs < 0) {
			C2D_ImageTint tt;
			C2D_AlphaImageTint(&tt, envA / 255.0f);
			C2D_DrawParams dp = { { ex, cy, ENV_W * es, 58 * es * fs }, { 75 * es, 48 * es * fs }, 0.31f, ang };
			C2D_DrawImage(C2D_SpriteSheetGetImage(ui, ui_env_flap_idx), &dp, &tt);
		}
		if (!flying) { // the card shrinks and slides into the envelope
			float k = easeOut(t / 0.6f), slide = easeOut((t - 0.45f) / 0.35f);
			float sc = 1 - 0.67f * k, w = 400 * sc, h = 240 * sc;
			float x = 200 - w / 2 + (cx - 200), y = 120 - h / 2 + (cy - 128) * k - 18 * k + 22 * slide;
			if (cardP) C2D_DrawImageAt(C2D_SpriteSheetGetImage(cardP, 0), x - iod * 2, y, 0.32f, NULL, sc, sc);
			if (cardT) C2D_DrawImageAt(C2D_SpriteSheetGetImage(cardT, 0), x + iod * 3, y, 0.33f, NULL, sc, sc);
		}
		envPart(ui_env_front_idx, 0, 0, ENV_W, ENV_H, ex, cy, es, ang, 0.36f, envA);
		if (fs > 0) {
			C2D_DrawParams dp = { { ex, cy, ENV_W * es, 58 * es * fs }, { 75 * es, 48 * es * fs }, 0.37f, ang };
			C2D_DrawImage(C2D_SpriteSheetGetImage(ui, ui_env_flap_idx), &dp, NULL);
		}
		if (t > 1.05f) { // wax seal stamps with a bounce
			float st = (t - 1.05f) / 0.3f;
			float ss = st >= 1 ? 1 : 1 + 1.6f * (1 - easeOut(st)) - 0.25f * sinf(st * (float)M_PI);
			envPart(ui_seal_idx, 55, 36, 40, 40, ex + iod, cy, es * ss, ang, 0.38f, 255);
		}
	}
	// phase E: «Отправлено!» in gold
	if (t > 2.6f) {
		float k = easeOut((t - 2.6f) / 0.4f), fade = fminf(1, (ANIM_LEN - t) / 0.5f);
		u8 a = (u8)(255 * fade);
		float sc = (0.6f + 0.6f * k) * (1 + 0.04f * sinf(t * 8));
		const char *done = TR("Отправлено!", "Sent!");
		outlined(done, 200 + iod * 6, 84 - 20 * sc, sc * 1.2f, C2D_Color32(255, 220, 90, a), C2D_AlignCenter, 0);
		char b[96];
		snprintf(b, sizeof b, TR("Для: %s", "To: %s"), flyName);
		outlined(b, 200 + iod * 4, 132, 0.75f, C2D_Color32(255, 200, 230, a), C2D_AlignCenter, 0);
		outlined(TR("Смотри на candles3ds.github.io", "See it at candles3ds.github.io"), 200 + iod * 3, 162, 0.5f,
		         C2D_Color32(255, 255, 255, a), C2D_AlignCenter, 0);
	}
}

static void drawParticles(float iod)
{
	static const int IMG[4] = { ui_twinkle_idx, ui_heart_pink_idx, ui_heart_red_idx, ui_heart_gold_idx };
	for (int i = 0; i < NP; i++) {
		Particle *p = &parts[i];
		if (p->t >= p->life) continue;
		float f = p->t / p->life, a = f < 0.15f ? f / 0.15f : 1 - (f - 0.15f) / 0.85f;
		C2D_ImageTint t;
		C2D_AlphaImageTint(&t, a);
		C2D_Image im = C2D_SpriteSheetGetImage(ui, IMG[p->img]);
		float w = im.subtex->width * p->sc, h = im.subtex->height * p->sc;
		C2D_DrawParams dp = { { p->x + iod * 8, p->y, w, h }, { w / 2, h / 2 }, 0.8f, p->img ? sinf(p->rot) * 0.4f : p->rot };
		C2D_DrawImage(im, &dp, &t);
	}
}

static void drawTop(float iod)
{
	if (splashT > 0) {
		uiImg(lang ? ui_splash_en_idx : ui_splash_ru_idx, 0, 0, 1, 1);
		return;
	}
	if (animT >= 0) {
		C2D_DrawRectangle(0, 0, 0.1f, 400, 240, C2D_Color32(90, 20, 60, 255), C2D_Color32(90, 20, 60, 255),
		                  C2D_Color32(30, 5, 25, 255), C2D_Color32(30, 5, 25, 255));
		drawSendAnim(iod);
		drawParticles(iod);
		if (toastT > 0 && animT > 3.0f) goto toastOnly;
		return;
	}
	float sc = 1, x0 = 0, y0 = 0;
	if (cardP) C2D_DrawImageAt(C2D_SpriteSheetGetImage(cardP, 0), x0 - iod * 2, y0, 0.2f, NULL, sc, sc);
	if (cardT) C2D_DrawImageAt(C2D_SpriteSheetGetImage(cardT, 0), x0 + iod * 5, y0, 0.3f, NULL, sc, sc);
	// twinkles: stars that grow, spin a little and fade
	C2D_Image st = C2D_SpriteSheetGetImage(ui, ui_twinkle_idx);
	for (int i = 0; i < NTW; i++) {
		Twinkle *s = &tw[i];
		if (s->t < 0) continue;
		float p = s->t / s->life, a = sinf(p * (float)M_PI);
		C2D_ImageTint tint;
		C2D_PlainImageTint(&tint, C2D_Color32(255, 250, 220, (u8)(a * 255)), 0);
		float z = s->size * (0.4f + a);
		C2D_DrawParams dp = { { x0 + s->x * sc + iod * 8, y0 + s->y * sc, 32 * z, 32 * z }, { 16 * z, 16 * z }, 0.4f, p * 1.2f };
		C2D_DrawImage(st, &dp, &tint);
	}
	drawParticles(iod);
	if (subs)
		outlined(CARD_EN[cur], 200, 216, 0.5f, C2D_Color32(255, 255, 255, 255), C2D_AlignCenter, 0);
toastOnly:
	if (toastT > 0) {
		u8 a = (u8)fminf(255, toastT * 400);
		C2D_DrawRectSolid(30, 6, 0.95f, 340, 24, C2D_Color32(120, 20, 60, (u8)(a * 0.8f)));
		text(toast, 200, 9, 0.55f, C2D_Color32(255, 240, 200, a), C2D_AlignCenter, 0);
	}
}

static void drawBottom(void)
{
	uiImg(ui_bg_bottom_idx, 0, 0, 1, 1);
	text(TR("Блестяшки", "Blestyashki"), 6, 4, 0.55f, C2D_Color32(255, 235, 160, 255), 0, 0);
	int page = cur / 20, pages = (NCARDS + 19) / 20;
	char pg[32];
	snprintf(pg, sizeof pg, "< %d/%d >", page + 1, pages);
	text(pg, 160, 4, 0.55f, C2D_Color32(255, 255, 255, 255), C2D_AlignCenter, 0);
	char b[64];
	s64 n = netTotal();
	if (n >= 0) snprintf(b, sizeof b, TR("в мире: %lld", "worldwide: %lld"), (long long)n);
	else snprintf(b, sizeof b, TR("отправлено: %d", "sent: %d"), sentHere);
	text(b, 314, 5, 0.5f, C2D_Color32(255, 255, 255, 255), C2D_AlignRight, 0);
	for (int i = page * 20; i < NCARDS && i < page * 20 + 20; i++) {
		int j = i - page * 20;
		float x = 8 + (j % 5) * 62, y = 32 + (j / 5) * 42;
		uiImg(ui_th00_idx + i, x, y, 1, 1);
		if (i == cur) {
			float p = 0.5f + 0.5f * sinf(timeSec * 6);
			C2D_ImageTint t;
			C2D_PlainImageTint(&t, C2D_Color32(255, 255, 255, (u8)(160 + 95 * p)), 0);
			C2D_DrawImageAt(C2D_SpriteSheetGetImage(ui, ui_sel_idx), x - 3, y - 3, 0.6f, &t, 1, 1);
		}
	}
	// the selected card: a little arrow hint, or the card in your hand while dragging
	{
		int j = cur - page * 20;
		float hx = 8 + (j % 5) * 62 + 30, hy = 32 + (j / 5) * 42;
		if (!dragOn && backT <= 0 && animT < 0) {
			float b = sinf(timeSec * 5) * 2;
			outlined("↑", hx, hy - 12 + b, 0.5f, C2D_Color32(255, 240, 120, 255), C2D_AlignCenter, 0);
		}
		float gx = 0, gy = 0, gs = 0;
		if (dragOn) { gx = dragX; gy = dragY; gs = 2.2f; }
		else if (backT > 0) { // spring back to the grid
			float k = backT / 0.25f;
			gx = hx + (backX - hx) * k;
			gy = hy + 18 + (backY - hy - 18) * k;
			gs = 1 + 1.2f * k;
		}
		if (gs > 0) {
			C2D_DrawRectSolid(0, 26, 0.7f, 320, 214, C2D_Color32(40, 0, 20, dragOn ? 110 : (u8)(110 * backT / 0.25f)));
			if (dragOn) {
				float p = 0.5f + 0.5f * sinf(timeSec * 8);
				outlined(TR("↑ Смахни вверх, чтобы отправить ↑", "↑ Flick it up to send ↑"), 160, 34 + p * 3, 0.55f,
				         C2D_Color32(255, 235, 140, 255), C2D_AlignCenter, 0);
			}
			C2D_ImageTint glow;
			C2D_PlainImageTint(&glow, C2D_Color32(255, 230, 150, 255), 1);
			C2D_Image th = C2D_SpriteSheetGetImage(ui, ui_th00_idx + cur);
			float tilt = fmaxf(-0.35f, fminf(0.35f, -dragVY / 4000.0f));
			C2D_DrawParams dp = { { gx, gy, 66 * gs, 42 * gs }, { 33 * gs, 21 * gs }, 0.72f, tilt * 0.3f };
			C2D_DrawImage(C2D_SpriteSheetGetImage(ui, ui_sel_idx), &dp, &glow);
			C2D_DrawParams dp2 = { { gx, gy, 60 * gs, 36 * gs }, { 30 * gs, 18 * gs }, 0.73f, tilt * 0.3f };
			C2D_DrawImage(th, &dp2, NULL);
		}
	}
	uiImg(subs ? ui_btn_sub_on_idx : ui_btn_sub_off_idx, 8, 202, 1, 1);
	uiImg(lang ? ui_btn_send_en_idx : ui_btn_send_ru_idx, 92, 202, 1, 1);
	uiImg(music ? ui_btn_music_on_idx : ui_btn_music_off_idx, 236, 202, 1, 1);
}

// ------------------------------------------------------------------ main
int main(void)
{
	romfsInit();
	gfxInitDefault();
	gfxSet3D(true);
	osSetSpeedupEnable(true);
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 2);
	C2D_Prepare();
	C3D_RenderTarget *topL = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	C3D_RenderTarget *topR = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
	C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	ui = C2D_SpriteSheetLoad("romfs:/gfx/ui.t3x");
	tbuf = C2D_TextBufNew(4096);

	lang = 1;
	if (R_SUCCEEDED(cfguInit())) {
		u8 l = CFG_LANGUAGE_EN;
		CFGU_GetSystemLanguage(&l);
		lang = (l == CFG_LANGUAGE_RU) ? 0 : 1;
		cfguExit();
	}
	subs = lang == 1; // English subtitles by default outside Russia
	srand(time(NULL));
	load();
	audioInit();
	setMusic(music);
	netInit();
	loadCard(cur);

	while (aptMainLoop()) {
		hidScanInput();
		u32 down = hidKeysDown(), held = hidKeysHeld();
		(void)held;
		touchPosition tp;
		hidTouchRead(&tp);
		float dt = 1 / 60.0f;
		timeSec += dt;
		if (down & KEY_START) break;

		if (splashT > 0) {
			splashT -= dt;
			if (down & (KEY_A | KEY_B | KEY_TOUCH)) splashT = 0;
			if (splashT <= 0) sfx(&sparkleBuf);
		} else if (animT < 0) {
			int before = cur;
			if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) selectCard(cur + 1);
			if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) selectCard(cur - 1);
			if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) selectCard(cur + 5);
			if (down & (KEY_DUP | KEY_CPAD_UP)) selectCard(cur - 5);
			int pages = (NCARDS + 19) / 20;
			if (down & KEY_R) selectCard((cur / 20 + 1) % pages * 20);
			if (down & KEY_L) selectCard((cur / 20 + pages - 1) % pages * 20);
			if (down & KEY_X) { subs = !subs; save(); }
			if (down & KEY_Y) { music = !music; setMusic(music); save(); }
			if (down & KEY_TOUCH) {
				if (tp.py < 26 && tp.px >= 110 && tp.px < 210) { // page arrows in the header
					if (tp.px < 160) selectCard((cur / 20 + pages - 1) % pages * 20);
					else selectCard((cur / 20 + 1) % pages * 20);
				} else if (tp.py >= 30 && tp.py < 200) {
					int c = (tp.px - 6) / 62, r = (tp.py - 30) / 42, idx = cur / 20 * 20 + r * 5 + c;
					if (c >= 0 && c < 5 && r >= 0 && r < 4 && idx < NCARDS) {
						if (idx == cur) { // grab it
							dragOn = true;
							dragX = tp.px;
							dragY = tp.py;
							dragVY = 0;
							dragT = 0;
							sfx(&tickBuf);
						} else
							selectCard(idx);
					}
				} else if (tp.py >= 202) {
					if (tp.px < 88) { subs = !subs; save(); }
					else if (tp.px < 232) sendCard();
					else { music = !music; setMusic(music); save(); }
				}
			}
			if (down & KEY_A) sendCard();
			if (dragOn) {
				if (held & KEY_TOUCH) {
					float vy = (tp.py - dragY) / dt;
					dragVY = dragVY * 0.6f + vy * 0.4f;
					dragX = tp.px;
					dragY = tp.py;
					dragT += dt;
					if (rand() % 3 == 0) emit(200 + (dragX - 160) * 0.5f, 250, frand(-20, 20), frand(-120, -60), 0.8f, 0.4f, 0, 0);
				} else { // released: a real flick upward sends it, otherwise it springs back
					dragOn = false;
					if (dragVY < -500 || dragY < 70) {
						for (int i = 0; i < 24; i++)
							emit(frand(120, 280), 245, frand(-60, 60), frand(-260, -140), frand(0.6f, 1.0f), frand(0.4f, 0.8f), rand() % 4, 80);
						sendCard();
					} else {
						backT = 0.25f;
						backX = dragX;
						backY = dragY;
					}
				}
			}
			if (cur != before) save();
		}
		loadCard(cur);

		int r = netTakeResult();
		if (r && waitingResult) {
			waitingResult = false;
			showToast(r > 0 ? TR("Открытка на сайте! candles3ds.github.io", "The card is on the site! candles3ds.github.io")
			                : TR("Не долетела... Проверь интернет", "It didn't make it... Check the internet"));
			if (r > 0) sfx(&sparkleBuf);
		}
		if (toastT > 0) toastT -= dt;
		if (backT > 0) backT -= dt;
		if (animT >= 0) {
			float before = animT;
			animT += dt;
			if (before < 0.05f && animT >= 0.05f) sfx(&tickBuf);
			if (!stamped && animT >= 1.05f) { // the seal lands: a puff of sparkles
				stamped = true;
				sfx(&sparkleBuf);
				for (int i = 0; i < 18; i++) {
					float a = frand(0, 6.28f), v = frand(40, 120);
					emit(200, 134, cosf(a) * v, sinf(a) * v, frand(0.4f, 0.8f), frand(0.4f, 0.8f), i % 3 ? 0 : 1, 60);
				}
			}
			if (before < 1.55f && animT >= 1.55f) sfx(&sendBuf);
			if (animT > 1.6f && animT < 2.7f) { // glitter trail behind the envelope
				float f = easeIn((animT - 1.6f) / 1.1f);
				float ex = 200 + 300 * f, ey = 128 - 230 * f + sinf(f * 3.14f) * -40;
				for (int k = 0; k < 3; k++)
					emit(ex + frand(-20, 20), ey + frand(-10, 10), frand(-30, 30), frand(10, 50), frand(0.5f, 1.1f), frand(0.3f, 0.7f),
					     rand() % 5 ? 0 : 1 + rand() % 3, 40);
			}
			if (!burst && animT >= 2.6f) { // fireworks of hearts and stars
				burst = true;
				for (int i = 0; i < 90; i++) {
					float a = frand(0, 6.28f), v = frand(60, 230);
					emit(200, 110, cosf(a) * v, sinf(a) * v - 60, frand(1.0f, 1.8f), frand(0.5f, 1.2f), rand() % 4, 120);
				}
			}
			if (animT >= 2.9f && animT < 4.2f && rand() % 3 == 0) // glitter rain
				emit(frand(0, 400), -10, frand(-10, 10), frand(40, 90), frand(1.2f, 2.0f), frand(0.25f, 0.5f), 0, 10);
			if (animT >= ANIM_LEN) animT = -1;
		}
		for (int i = 0; i < NP; i++) {
			Particle *q = &parts[i];
			if (q->t >= q->life) continue;
			q->t += dt;
			q->vy += q->grav * dt;
			q->vx *= 0.985f;
			q->x += q->vx * dt;
			q->y += q->vy * dt;
			q->rot += q->vr * dt;
		}
		for (int i = 0; i < NTW; i++) {
			tw[i].t += dt;
			if (tw[i].t > tw[i].life) spawnTwinkle(&tw[i]);
		}

		float slider = osGet3DSliderState();
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TextBufClear(tbuf);
		C2D_TargetClear(topL, C2D_Color32(40, 10, 25, 255));
		C2D_SceneBegin(topL);
		drawTop(-slider);
		if (slider > 0) {
			C2D_TargetClear(topR, C2D_Color32(40, 10, 25, 255));
			C2D_SceneBegin(topR);
			drawTop(slider);
		}
		C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
		C2D_SceneBegin(bot);
		drawBottom();
		C3D_FrameEnd(0);
	}

	save();
	netExit();
	if (audioOk) ndspExit();
	if (cardP) C2D_SpriteSheetFree(cardP);
	if (cardT) C2D_SpriteSheetFree(cardT);
	C2D_SpriteSheetFree(ui);
	C2D_TextBufDelete(tbuf);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	romfsExit();
	return 0;
}
