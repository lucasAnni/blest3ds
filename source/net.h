#pragma once
#include <3ds.h>

// Sends cards to the website (https://candles3ds.github.io, tab «Открытки») through Supabase.
// Everything runs on a background thread; offline nothing happens and nothing blocks.
void netInit(void);
void netExit(void);
bool netEnabled(void);
void netSendCard(int card, const char *name, const char *sender, int lang);
void netRefreshTotal(void);
s64 netTotal(void);     // cards ever sent worldwide, -1 if unknown
int netTakeResult(void); // once per send: 1 = reached the site, -1 = failed, 0 = nothing new
