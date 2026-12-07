// Website sync through Supabase REST on a background thread (curl + mbedtls).
#include "net.h"
#include "config.h"
#include <curl/curl.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SOC_BUF_SIZE 0x100000
#define QMAX 8

enum { J_SEND, J_TOTAL };
typedef struct {
	int kind, card, lang;
	char name[64], sender[64];
} Job;

static u32 *socBuf;
static bool socOk, running;
static Thread worker;
static LightLock lock;
static LightEvent wake;
static Job queue[QMAX];
static int qHead, qCount;
static volatile s64 total = -1;
static volatile int result;

bool netEnabled(void) { return socOk && SUPABASE_URL[0] && SUPABASE_KEY[0]; }
s64 netTotal(void) { return total; }

int netTakeResult(void)
{
	int r = result;
	result = 0;
	return r;
}

static void push(const Job *j)
{
	if (!netEnabled()) return;
	LightLock_Lock(&lock);
	if (qCount < QMAX) {
		queue[(qHead + qCount) % QMAX] = *j;
		qCount++;
	}
	LightLock_Unlock(&lock);
	LightEvent_Signal(&wake);
}

static void jsonStr(char *dst, size_t cap, const char *s) // minimal JSON escaping
{
	size_t n = 0;
	for (; *s && n + 7 < cap; s++) {
		unsigned char c = (unsigned char)*s;
		if (c == '"' || c == '\\') { dst[n++] = '\\'; dst[n++] = c; }
		else if (c < 0x20) n += sprintf(dst + n, "\\u%04x", c);
		else dst[n++] = c;
	}
	dst[n] = 0;
}

typedef struct { char data[256]; size_t len; } Body;

static size_t sink(char *p, size_t sz, size_t n, void *ud)
{
	Body *b = ud;
	size_t len = sz * n;
	if (b) {
		size_t room = sizeof b->data - 1 - b->len;
		size_t k = len < room ? len : room;
		memcpy(b->data + b->len, p, k);
		b->len += k;
		b->data[b->len] = 0;
	}
	return len;
}

static int onProgress(void *ud, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d)
{
	(void)ud; (void)a; (void)b; (void)c; (void)d;
	return running ? 0 : 1; // abort transfers when the app quits
}

static long request(const char *path, const char *body, Body *out)
{
	CURL *h = curl_easy_init();
	if (!h) return 0;
	char url[256], key[512];
	snprintf(url, sizeof url, "%s%s", SUPABASE_URL, path);
	snprintf(key, sizeof key, "apikey: %s", SUPABASE_KEY);
	struct curl_slist *hl = NULL;
	hl = curl_slist_append(hl, key);
	hl = curl_slist_append(hl, "Content-Type: application/json");
	hl = curl_slist_append(hl, "Prefer: return=minimal");
	curl_easy_setopt(h, CURLOPT_URL, url);
	curl_easy_setopt(h, CURLOPT_HTTPHEADER, hl);
	curl_easy_setopt(h, CURLOPT_USERAGENT, "blest3ds/1.0");
	curl_easy_setopt(h, CURLOPT_CAINFO, "romfs:/cacert.pem");
	curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 10L);
	curl_easy_setopt(h, CURLOPT_TIMEOUT, 20L);
	curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, sink);
	curl_easy_setopt(h, CURLOPT_WRITEDATA, out);
	curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onProgress);
	curl_easy_setopt(h, CURLOPT_POSTFIELDS, body ? body : "{}");
	long code = 0;
	if (curl_easy_perform(h) == CURLE_OK) curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
	curl_slist_free_all(hl);
	curl_easy_cleanup(h);
	return code;
}

static void fetchTotal(void) // rpc/card_total returns a bare number
{
	Body b = { "", 0 };
	long code = request("/rest/v1/rpc/card_total", "{}", &b);
	if (code < 200 || code >= 300) return;
	char *end;
	long long v = strtoll(b.data, &end, 10);
	if (end != b.data && v >= 0) total = v;
}

static void run(const Job *j)
{
	if (j->kind == J_TOTAL) {
		fetchTotal();
		return;
	}
	char body[512], name[200], sender[200];
	jsonStr(name, sizeof name, j->name);
	jsonStr(sender, sizeof sender, j->sender);
	if (sender[0])
		snprintf(body, sizeof body, "{\"card\":%d,\"name\":\"%s\",\"sender\":\"%s\",\"lang\":\"%s\"}", j->card, name, sender, j->lang ? "en" : "ru");
	else
		snprintf(body, sizeof body, "{\"card\":%d,\"name\":\"%s\",\"lang\":\"%s\"}", j->card, name, j->lang ? "en" : "ru");
	long code = request("/rest/v1/cards", body, NULL);
	result = (code >= 200 && code < 300) ? 1 : -1;
	if (result > 0) fetchTotal();
}

static void loop(void *arg)
{
	(void)arg;
	while (running) {
		LightEvent_WaitTimeout(&wake, 60000000000LL);
		for (;;) {
			Job j;
			LightLock_Lock(&lock);
			bool have = qCount > 0;
			if (have) {
				j = queue[qHead];
				qHead = (qHead + 1) % QMAX;
				qCount--;
			}
			LightLock_Unlock(&lock);
			if (!have || !running) break;
			run(&j);
		}
	}
}

void netInit(void)
{
	if (!SUPABASE_URL[0] || !SUPABASE_KEY[0]) return;
	socBuf = memalign(0x1000, SOC_BUF_SIZE);
	if (!socBuf || R_FAILED(socInit(socBuf, SOC_BUF_SIZE))) {
		free(socBuf);
		socBuf = NULL;
		return;
	}
	socOk = true;
	curl_global_init(CURL_GLOBAL_DEFAULT);
	LightLock_Init(&lock);
	LightEvent_Init(&wake, RESET_ONESHOT);
	running = true;
	s32 prio = 0x30;
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	worker = threadCreate(loop, NULL, 0x20000, prio + 1, -2, false);
	if (!worker) running = false;
	netRefreshTotal();
}

void netExit(void)
{
	if (!socOk) return;
	if (worker) {
		running = false;
		LightEvent_Signal(&wake);
		if (R_SUCCEEDED(threadJoin(worker, 3000000000ULL))) threadFree(worker);
		worker = NULL;
	}
	curl_global_cleanup();
	socExit();
	free(socBuf);
	socOk = false;
}

void netSendCard(int card, const char *name, const char *sender, int lang)
{
	Job j = { J_SEND, card, lang, "", "" };
	snprintf(j.name, sizeof j.name, "%s", name);
	snprintf(j.sender, sizeof j.sender, "%s", sender ? sender : "");
	push(&j);
}

void netRefreshTotal(void)
{
	Job j = { J_TOTAL, 0, 0, "", "" };
	push(&j);
}
