// Wallet for Nintendo 3DS
// Track money in and out. Top screen: balance + history. Bottom screen: controls.
// Data is stored on the SD card at sdmc:/3ds/Wallet/wallet.dat

#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

#define MAX_TX      500
#define NOTE_LEN    32
#define DATA_DIR    "sdmc:/3ds/Wallet"
#define DATA_FILE   "sdmc:/3ds/Wallet/wallet.dat"
#define MAGIC       0x574C4C54u  // 'WLLT'
#define VERSION     1u
#define MAX_CENTS   9999999999LL
#define ROWS        20

typedef struct {
    s64    cents;            // positive = money in, negative = money out
    s64    when;             // unix time
    char   note[NOTE_LEN];
} Tx;

typedef struct {
    u32 magic;
    u32 version;
    u32 count;
} Header;

static Tx   txs[MAX_TX];
static u32  txCount = 0;
static int  selected = 0;
static int  scrollTop = 0;
static char status[64] = "";

static PrintConsole topScreen, bottomScreen;

// ---------------------------------------------------------------- storage

static bool saveData(void) {
    mkdir("sdmc:/3ds", 0777);
    mkdir(DATA_DIR, 0777);
    FILE *f = fopen(DATA_FILE ".tmp", "wb");
    if (!f) return false;
    Header h = { MAGIC, VERSION, txCount };
    bool ok = fwrite(&h, sizeof h, 1, f) == 1 &&
              (txCount == 0 || fwrite(txs, sizeof(Tx), txCount, f) == txCount);
    ok = (fclose(f) == 0) && ok;
    if (!ok) { remove(DATA_FILE ".tmp"); return false; }
    remove(DATA_FILE);
    return rename(DATA_FILE ".tmp", DATA_FILE) == 0;
}

static void loadData(void) {
    txCount = 0;
    FILE *f = fopen(DATA_FILE, "rb");
    if (!f) return;
    Header h;
    if (fread(&h, sizeof h, 1, f) == 1 && h.magic == MAGIC &&
        h.version == VERSION && h.count <= MAX_TX) {
        if (h.count == 0 || fread(txs, sizeof(Tx), h.count, f) == h.count)
            txCount = h.count;
    }
    fclose(f);
}

// ---------------------------------------------------------------- helpers

static s64 balance(void) {
    s64 b = 0;
    for (u32 i = 0; i < txCount; i++) b += txs[i].cents;
    return b;
}

static void fmtMoney(char *out, size_t n, s64 cents) {
    const char *sign = cents < 0 ? "-" : "";
    s64 a = cents < 0 ? -cents : cents;
    snprintf(out, n, "%s%lld.%02lld", sign, (long long)(a / 100), (long long)(a % 100));
}

// Returns true and fills `out` if the user confirmed.
static bool askText(const char *hint, char *out, size_t n, bool numpad) {
    SwkbdState kb;
    swkbdInit(&kb, numpad ? SWKBD_TYPE_NUMPAD : SWKBD_TYPE_NORMAL, 2, (int)n - 1);
    swkbdSetHintText(&kb, hint);
    if (numpad) swkbdSetNumpadKeys(&kb, '.', 0);
    else        swkbdSetValidation(&kb, SWKBD_ANYTHING, 0, 0);
    out[0] = '\0';
    SwkbdButton b = swkbdInputText(&kb, out, n);
    return b == SWKBD_BUTTON_RIGHT;
}

// Parse "12", "12.5", "12.50", "0.99" into cents. Returns false if invalid.
static bool parseCents(const char *s, s64 *out) {
    s64 whole = 0, frac = 0;
    int fracDigits = 0;
    bool seenDot = false, any = false;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') {
            any = true;
            if (!seenDot) {
                whole = whole * 10 + (*s - '0');
                if (whole > MAX_CENTS / 100) return false;
            } else if (fracDigits < 2) {
                frac = frac * 10 + (*s - '0');
                fracDigits++;
            }
        } else if (*s == '.' && !seenDot) {
            seenDot = true;
        } else {
            return false;
        }
    }
    if (!any) return false;
    if (fracDigits == 1) frac *= 10;
    *out = whole * 100 + frac;
    return *out > 0;
}

// ---------------------------------------------------------------- actions

static void addTransaction(bool income) {
    char amt[16], note[NOTE_LEN];
    if (!askText(income ? "Amount received" : "Amount spent", amt, sizeof amt, true)) return;

    s64 cents;
    if (!parseCents(amt, &cents)) {
        snprintf(status, sizeof status, "Invalid amount");
        return;
    }
    if (txCount >= MAX_TX) {
        snprintf(status, sizeof status, "History full (%d). Delete some.", MAX_TX);
        return;
    }
    if (!income && balance() - cents < -MAX_CENTS) {
        snprintf(status, sizeof status, "Amount too large");
        return;
    }
    if (income && balance() + cents > MAX_CENTS) {
        snprintf(status, sizeof status, "Amount too large");
        return;
    }

    if (!askText("Note (what was it for?)", note, sizeof note, false)) note[0] = '\0';
    if (note[0] == '\0') strncpy(note, income ? "Money in" : "Money out", NOTE_LEN - 1);

    // newest first
    memmove(&txs[1], &txs[0], sizeof(Tx) * txCount);
    txs[0].cents = income ? cents : -cents;
    txs[0].when  = (s64)time(NULL);
    strncpy(txs[0].note, note, NOTE_LEN - 1);
    txs[0].note[NOTE_LEN - 1] = '\0';
    txCount++;
    selected = 0;
    scrollTop = 0;

    snprintf(status, sizeof status, saveData() ? "Saved." : "SAVE FAILED (SD card?)");
}

static void deleteSelected(void) {
    if (txCount == 0) return;
    if ((u32)selected >= txCount) selected = (int)txCount - 1;
    memmove(&txs[selected], &txs[selected + 1], sizeof(Tx) * (txCount - selected - 1));
    txCount--;
    if (selected >= (int)txCount && selected > 0) selected--;
    snprintf(status, sizeof status, saveData() ? "Deleted." : "SAVE FAILED (SD card?)");
}

// ---------------------------------------------------------------- drawing

static void drawTop(void) {
    consoleSelect(&topScreen);
    consoleClear();

    char b[24];
    fmtMoney(b, sizeof b, balance());
    printf("\x1b[1;1H\x1b[36m  === WALLET ===\x1b[0m\n\n");
    printf("  Balance: %s%s\x1b[0m\n", balance() < 0 ? "\x1b[31m" : "\x1b[32m", b);
    printf("  Transactions: %lu\n\n", (unsigned long)txCount);

    if (txCount == 0) {
        printf("  No transactions yet.\n  Press X to add money, Y to spend.\n");
        return;
    }

    if (selected < scrollTop) scrollTop = selected;
    if (selected >= scrollTop + ROWS) scrollTop = selected - ROWS + 1;

    for (int i = scrollTop; i < (int)txCount && i < scrollTop + ROWS; i++) {
        char amt[24], date[16];
        time_t t = (time_t)txs[i].when;
        struct tm *tm = localtime(&t);
        if (tm) strftime(date, sizeof date, "%d/%m", tm);
        else    strcpy(date, "--/--");
        fmtMoney(amt, sizeof amt, txs[i].cents);
        printf("%s%s %s%10s\x1b[0m %-20.20s\n",
               i == selected ? "\x1b[47;30m>" : " ",
               date,
               txs[i].cents < 0 ? "\x1b[31m" : "\x1b[32m",
               amt,
               txs[i].note);
    }
}

static void drawBottom(void) {
    consoleSelect(&bottomScreen);
    consoleClear();
    printf("\x1b[2;1H\x1b[36m Controls\x1b[0m\n\n");
    printf(" X ......... Add money\n");
    printf(" Y ......... Spend money\n");
    printf(" Up/Down ... Select transaction\n");
    printf(" L / R ..... Page up / down\n");
    printf(" SELECT .... Delete selected\n");
    printf(" START ..... Quit\n\n");
    if (status[0]) printf(" \x1b[33m%s\x1b[0m\n", status);
}

// ---------------------------------------------------------------- main

int main(void) {
    gfxInitDefault();
    consoleInit(GFX_TOP, &topScreen);
    consoleInit(GFX_BOTTOM, &bottomScreen);

    loadData();
    drawTop();
    drawBottom();

    bool confirmDelete = false;

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        bool redraw = false;

        if (down & KEY_START) break;

        if (down & KEY_X) { status[0] = 0; addTransaction(true);  confirmDelete = false; redraw = true; }
        if (down & KEY_Y) { status[0] = 0; addTransaction(false); confirmDelete = false; redraw = true; }

        if (down & KEY_DOWN) { if (selected + 1 < (int)txCount) selected++; confirmDelete = false; redraw = true; }
        if (down & KEY_UP)   { if (selected > 0) selected--;               confirmDelete = false; redraw = true; }
        if (down & KEY_R)    { selected += ROWS; if (selected >= (int)txCount) selected = txCount ? (int)txCount - 1 : 0; redraw = true; }
        if (down & KEY_L)    { selected -= ROWS; if (selected < 0) selected = 0; redraw = true; }

        if (down & KEY_SELECT) {
            if (txCount == 0) {
                snprintf(status, sizeof status, "Nothing to delete.");
            } else if (!confirmDelete) {
                snprintf(status, sizeof status, "Press SELECT again to delete.");
                confirmDelete = true;
            } else {
                deleteSelected();
                confirmDelete = false;
            }
            redraw = true;
        }

        if (redraw) { drawTop(); drawBottom(); }

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    gfxExit();
    return 0;
}
