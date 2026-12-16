// T297 S6: the start panel is drawn at most twice a second (drawgate.h), a step change forced draws included; a held-back step is drawn at the next due draw, and the urgent
// draws (the first picture, the failure text, the last one before the hand-over) are never held back. A fake clock and a draw counter around the gate, as hostui.cc's
// start_screen_update uses it; the wiring in hostui.cc (progress forces no draw but a new line after the hand-over step, T304; the row label comes from the message, the step's own name)
// is read from its source.
#include "drawgate.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <fstream>
#include <sstream>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// the panel as hostui.cc has it: the state progress() sets, the picture the draw shows
static int st_step, st_shown;
static DrawGate gate;
static void update(uint32_t now, bool urgent)
{
    if (!dg_due(gate, now, urgent)) {
        return;
    }
    st_shown = st_step;
}
static void progress(uint32_t now, int step)
{
    st_step = step;
    update(now, false);                 // hostui.cc: a step change asks for no forced draw
}

int main(int argc, char **argv)
{
    CHECK(START_UPDATE_MS == 500u);
    // 100 progress calls in one second, the step changing every 100 ms: at most three draws (the first picture, then 500 ms, then 1000 ms)
    gate.last = 1000000; gate.draws = 1; st_shown = st_step = 0;      // the first picture drawn at the open
    for (int i = 1; i <= 100; i++) {
        progress(1000000 + (uint32_t)i * 10, i / 10 % 5);
    }
    CHECK(gate.draws <= 3 && gate.draws >= 2);
    // a step that changes inside the 500 ms window is not drawn at once, and not lost: the next due draw shows the one current then
    gate.last = 2000000; gate.draws = 1; st_shown = st_step = 0;
    progress(2000100, 1);
    CHECK(st_shown == 0 && gate.draws == 1);
    progress(2000300, 2);
    CHECK(st_shown == 0);
    progress(2000500, 2);
    CHECK(st_shown == 2 && gate.draws == 2);                          // step 1 was skipped, the current one is shown
    // the last picture before the hand-over (settle) and the failure text are urgent: drawn inside the window
    progress(2000600, 4);
    CHECK(st_shown == 2);
    update(2000610, true);
    CHECK(st_shown == 4 && gate.draws == 3);
    // the gap is kept from the draw that happened, an urgent draw included
    progress(2000900, 1);
    CHECK(st_shown == 4);
    progress(2001110, 1);
    CHECK(st_shown == 1);
    // a clock that wrapped
    gate.last = 0xFFFFFF00u;
    progress(0x100u, 3);
    CHECK(st_shown == 3);

    if (argc > 1) {
        std::ifstream f(argv[1]);
        std::stringstream ss;
        ss << f.rdbuf();
        std::string src = ss.str();
        auto in = [&](const char *n) { return src.find(n) != std::string::npos; };
        size_t pr = src.find("static int progress(int step, int pct, const char *msg, void *)");
        size_t pe = src.find("// hint_r:", pr);
        std::string body = pr != std::string::npos && pe != std::string::npos ? src.substr(pr, pe - pr) : "";
        // T304 (UX review): the one forced draw progress asks for is a new line after the hand-over step (the settings seesaw's line); a step change is never forced
        CHECK(!body.empty() && body.find("start_screen_update(step >= STEP_HANDOVER && st_msg[0] && strcmp(st_msg, st_shown_msg) != 0);") != std::string::npos &&
              body.find("start_screen_update(newstep)") == std::string::npos && body.find("start_screen_update(true)") == std::string::npos);
        CHECK(body.find("snprintf(st_msg") != std::string::npos);                       // the message names the row (D6): "Copying core to flash: application"
        CHECK(in("dg_due(st_gate, now_ms(), force)"));
        CHECK(in("\"Copying core to flash...\""));
        CHECK(!in("\"Bitstream into the flash drive\""));
        CHECK(in("st_text") && !in("st_mark") && !in("st_name["));                      // D12: one line of text and one bar, no row per step
        size_t st = src.find("static void start_screen_update(bool force)");
        std::string upd = st != std::string::npos ? src.substr(st, 700) : "";
        CHECK(upd.find("UPDATE_MS") == std::string::npos);                              // the start panel's rate is the gate's, not the other panels' constant
    }
    printf("%d checks, %d failed\n", checks, fails);
    return fails != 0;
}
