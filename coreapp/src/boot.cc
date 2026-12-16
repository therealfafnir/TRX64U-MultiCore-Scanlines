#include "boot.h"
#include "ops_glue.h"
#include "video.h"
#include "regset.h"
#include "engines.h"
#include "mediamounts.h"
#include "partial.h"
#include "picture.h"
#include "writeback.h"
#include "exec.h"
#include <stdio.h>
#include <string.h>
#include "corefolder.h"
#include "keyboard.h"

// T148: a core reads its ROMs from its own folder only. What lies in the old places is copied there first (rom_import: it does nothing once
// every spec has its file), then the folder is scanned. Without a .cor path (a developer start) the old search over the roots stays.
static RomStatus scan_roms(CoreCtx *c, RomResult *res, char *msg, int msglen)
{
    const CoreDesc *d = c->desc;
    char own[96], old[96];
    const char *own_dir = rom_own_dir(c->cor_path, own, sizeof(own)) ? own : 0;
    const char *first = c->board ? c->board->rom_dir : 0;
    if (own_dir) {
        rom_import(c->fs, d->folder, d->roms, d->nroms, own_dir, first, corefolder_old_roms(c->cor_path, old, sizeof(old)) ? old : 0);
    }
    return rom_scan(c->fs, d->folder, d->roms, d->nroms, res, msg, msglen, first, own_dir);
}

static uint8_t rombuf[1u << 19];

int boot_put_roms(CoreCtx *c, const RomResult *res, char *msg, int msglen)
{
    const CoreDesc *d = c->desc;
    for (int i = 0; i < d->nroms; i++) {
        const RomSpec &s = d->roms[i];
        if (s.into) {                             // T258: a part is put with the image it belongs to
            continue;
        }
        if (res[i].why[0]) {                      // T185 S3: an optional file that was refused: told on the screen's notice line and the console
            printf("[core] %s\n", res[i].why);
            if (!c->notice_pending) {
                snprintf(c->notice, sizeof(c->notice), "%s", res[i].why);
                c->notice_pending = true;
            }
        }
        if (res[i].status != ROM_FOUND) {
            continue;
        }
        if (res[i].hit.size > sizeof(rombuf) ||
            !(res[i].composed ? rom_compose(c->fs, d->roms, d->nroms, i, res, rombuf) : rom_read(c->fs, &res[i].hit, rombuf))) {
            if (res[i].composed) {
                snprintf(msg, msglen, "%s: cannot read the parts of the image in %s (the medium is gone?)", s.role, res[i].hit.dir);
            } else {
                snprintf(msg, msglen, "%s: cannot read %s/%s (the medium is gone?)", s.role, res[i].hit.dir, res[i].hit.name);
            }
            return 1;
        }
        OpIn in = in_blob("data", rombuf, res[i].hit.size);
        OpResult r;
        int rc = ops_call(c, s.put_op, &in, 1, &r);
        if (rc) {
            snprintf(msg, msglen, "%s", r.msg[0] ? r.msg : "the core did not take the ROM");
            return rc;
        }
        if (res[i].composed) {
            printf("[core] %s: made from its parts in %s (%u bytes)\n", s.role, res[i].hit.dir, (unsigned)res[i].hit.size);
        } else {
            printf("[core] %s: %s/%s (%u bytes)\n", s.role, res[i].hit.dir, res[i].hit.name, (unsigned)res[i].hit.size);
        }
    }
    c->rom_key_loaded = d->rom_key ? d->rom_key(c) : 0;      // T216 D16: what the ROMs now in the machine were chosen by
    // the ROM set (T104 5.2): the member the choice names, read like a named file and handed to the base's own placement
    if (d->romset) {
        RomHit hit;
        if (!romset_hit(c, &hit)) {
            snprintf(msg, msglen, "%s not found.", d->romset->role);
            return 1;
        }
        if (hit.size > sizeof(rombuf) || !rom_read(c->fs, &hit, rombuf)) {
            snprintf(msg, msglen, "%s: cannot read %s/%s", d->romset->role, hit.dir, hit.name);
            return 1;
        }
        OpIn in = in_blob("data", rombuf, hit.size);
        OpResult r;
        int rc = ops_call(c, "romset.put", &in, 1, &r);
        if (rc) {
            snprintf(msg, msglen, "%s", r.msg[0] ? r.msg : "the core did not take the ROM");
            return rc;
        }
    }
    return 0;
}

int boot_put_builtin_rom(CoreCtx *c, const char *put_op, char *msg, int msglen)
{
    bool known = false;
    for (int i = 0; put_op && i < c->desc->nroms; i++) {
        known = known || (c->desc->roms[i].put_op && !strcmp(c->desc->roms[i].put_op, put_op));
    }
    if (!known) {
        snprintf(msg, msglen, "no ROM of this core is put by \"%s\"", put_op ? put_op : "");
        return 1;
    }
    RomResult res[ROMS_MAX];
    if (scan_roms(c, res, msg, msglen) != ROM_FOUND) {
        return 1;
    }
    for (int i = 0; i < c->desc->nroms; i++) {
        if (!c->desc->roms[i].into && (!c->desc->roms[i].put_op || strcmp(c->desc->roms[i].put_op, put_op))) {
            res[i].status = ROM_MISSING;                 // only this one goes in
        }
    }
    return boot_put_roms(c, res, msg, msglen);
}

void boot_apply_settings(CoreCtx *c, bool all)
{
    picture_auto(true);                           // T288 D5: a Picture change in here is the start's, not the person's (the menu, REST and the web call regset_apply_setting directly)
    regset_apply(c, all);
    picture_auto(false);
}

// The one release of the machine at the end of every start (start, reload, restart, cold reset, the media set): a bitstream that run.cc found not to be this core's (P1-4,
// CoreCtx::identity_refused) is never released, whatever asks; the answer is the reason of the start notice.
static int release_core(CoreCtx *c, char *msg, int msglen)
{
    if (c->identity_refused) {
        snprintf(msg, msglen, "%s", c->identity_why);
        return 1;
    }
    c->desc->release(c, msg, msglen);
    c->started = true;
    return 0;
}

int boot_finish(CoreCtx *c, char *msg, int msglen)
{
    const CoreDesc *d = c->desc;
    if (c->video && !c->video->ready()) {
        c->video->init();
    }
    boot_apply_settings(c, true);
    if (c->media_restoring) {
        return 0;                                 // T180 D2: the start (or the media set) releases the machine once, after the media are in; the settings that depend on the program are in
    }
    c->io->delay_ms(d->reset_ms);
    return release_core(c, msg, msglen);
}

// T298: the program slot of a hooks core (CoreDesc::hooks_lib) that needs a program. Names compare as mount_notify does: no colon at the end, case ignored.
static bool slot_name_is(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    la -= la && a[la - 1] == ':';
    lb -= lb && b[lb - 1] == ':';
    return la == lb && !strncasecmp(a, b, la);
}

static bool ext_listed(const char *exts, const char *ext)
{
    if (!exts || !ext) {
        return false;
    }
    const size_t n = strlen(ext) - (ext[0] == '.');
    ext += ext[0] == '.';
    for (const char *p = exts; *p;) {
        while (*p == ',' || *p == ' ' || *p == '.') {
            p++;
        }
        size_t l = 0;
        while (p[l] && p[l] != ',' && p[l] != ' ') {
            l++;
        }
        if (l == n && !strncasecmp(p, ext, n)) {
            return true;
        }
        p += l;
    }
    return false;
}

// The [mount] slot the program file type mounts into: the one whose name a [[media]] entry takes that lists program_ext; with exactly one slot and no such entry, slot 0.
static int program_slot(const CoreDesc *d)
{
    const MountSlots *ms = d->mount_slots;
    for (int m = 0; m < d->nmedia; m++) {
        if (!ext_listed(d->media[m].exts, d->program_ext)) {
            continue;
        }
        for (int i = 0; i < ms->n; i++) {
            if (slot_name_is(ms->names[i], d->media[m].name)) {
                return i;
            }
        }
    }
    return ms->n == 1 ? 0 : -1;
}

// `release`: this call may release the machine when a program arrives (the after-operation sync); false where the caller releases itself (the start, a config load).
static void sync_program(CoreCtx *c, bool release)
{
    static bool busy;
    const CoreDesc *d = c->desc;
    if (busy || !d || !d->hooks_lib || !d->needs_program) {
        return;                                   // a core with its own code sets program_loaded itself (the NES): never overridden
    }
    if (c->lock && !c->lock->mine()) {
        return;                                   // an operation on the menu task without the core lock (a direct key row): slot_spec and init are "Task: lock"; the next locked operation catches the change
    }
    const int s = d->mount_slots && d->mount_slots->n > 0 ? program_slot(d) : -1;
    if (s < 0) {
        if (!c->program_slot_told) {
            c->program_slot_told = true;
            printf("[core] needs_program: no [mount] slot takes %s (a [[media]] entry that lists it, or one slot): the core waits as the record says\n", d->program_ext);
        }
        return;
    }
    const char *spec = d->mount_slots->spec(c, s);
    const bool have = spec && spec[0];
    if (have == c->program_loaded) {
        return;
    }
    if (c->media_restoring) {
        return;                                   // a restore or a config's mounts (a nested eject too): the flag is set after them, by the start or the config load; they release once
    }
    c->program_loaded = have;
    char msg[160];
    msg[0] = 0;
    busy = true;
    if (!have) {
        if (c->started) {
            d->init(c, msg, sizeof(msg));         // the hold, as the NES's eject holds: the menu cannot close until the next program
            printf("[core] program slot emptied: the machine is held\n");
        }
    } else if (release) {                         // not at the start or in a config load: they release
        printf("[core] program slot filled: starting\n");
        if (boot_finish(c, msg, sizeof(msg))) {
            snprintf(c->notice, sizeof(c->notice), "%s", msg);
            c->notice_pending = true;
        }
    }
    busy = false;
}

void program_sync(CoreCtx *c) { sync_program(c, true); }
void program_sync_flag(CoreCtx *c) { sync_program(c, false); }

static int need_program(CoreCtx *c, char *msg, int msglen)
{
    if (c->desc->needs_program && !c->program_loaded) {
        snprintf(msg, msglen, "%s first.", c->desc->needs_program);
        return 1;
    }
    return 0;
}

bool boot_offers_return(const CoreCtx *c)
{
    return !c->board || c->board->can_return_host;
}

bool boot_leave_key(int key)
{
    return key == KEY_BREAK || key == KEY_ESCAPE;
}

bool boot_cancel_key(int key)
{
    const int left_arrow = 0x60;                  // the C64 matrix's left arrow (the menu aliases it to ESC, its job's cancel)
    return key == KEY_ESCAPE || key == left_arrow;
}

BootResult boot_start(CoreCtx *c, BootUi *ui)
{
    const CoreDesc *d = c->desc;
    char msg[400];                              // the sentence of an image that can also be made from its parts names them (T258): longer than an operation's message (OP_MSG_MAX)
    if (d->romset || d->window_media || d->sector_media || d->mouse) {
        engines_of(c);                            // made here, on the one task there is, before any other task asks for it
    }
    if (d->init) {
        d->init(c, msg, sizeof(msg));
    }
    // step 4: the ROMs, as often as it takes. The core is never released with a required ROM missing or a file that did
    // not go in; inserting the medium is all it takes to go on.
    RomResult res[ROMS_MAX];
    RomWait wait;
    bool told = false;
    bool refused = false;                         // a ROM set found and refused: told at once, looked at again after 5 s (T104 5.1)
    const bool way_back = boot_offers_return(c);
    char shown[400 + 160];
    while (d->nroms || d->romset) {
        RomStatus st = d->nroms ? scan_roms(c, res, msg, sizeof(msg)) : ROM_FOUND;
        if (st == ROM_FOUND && d->romset) {
            st = romset_scan(c, msg, sizeof(msg));
        }
        if (st == ROM_FOUND) {
            if (d->romset) {
                romset_clear(c);                  // a cold start leaves nothing of the last run in the machine's RAM
            }
            int rc = boot_put_roms(c, res, msg, sizeof(msg));
            if (rc == 0) {
                break;
            }
            st = ROM_BAD_CONTENT;                 // the file was found but did not go in: told like a bad file
        }
        refused = d->romset && st >= ROM_WRONG_SIZE;
        if (wait.step(st, msg)) {
            snprintf(shown, sizeof(shown), "%s%s", msg, way_back ? "\n\nPress RUN/STOP to return to the host menu." : "");
            ui->message("ROM files", shown, true);
            told = true;
        }
        ui->tick();
        for (uint32_t waited = 0, total = refused ? 5000 : wait.delay_ms(); waited < total; waited += 50) {
            if (way_back && ui->leave_asked()) {
                char err[120];
                if (!ui->return_to_host(err, sizeof(err))) {          // it does not come back when it works; the core stays held and the wait goes on
                    snprintf(shown, sizeof(shown), "%s\n\nThe way back did not work: %s", msg, err);
                    ui->message("ROM files", shown, true);
                }
            }
            c->io->delay_ms(50);
        }
    }
    if (told) {
        ui->clear();
    }
    // steps 5 and 6: the window (the layer is the run loop's to hand over), the settings
    if (c->video) {
        c->video->init();
    }
    boot_apply_settings(c, true);
    mounts_restore(c, ui);                        // T180 D2: with "Persist medium mounts" the media of the last run, so that the core sees them from its first cycle
    c->after_op = program_sync;                   // T298: from here a mount or an eject of a hooks core's program slot, by whatever operation, is seen
    c->op_gate = mounts_op_gate;                  // T312 (final review A5): an operation that changes a slot is refused while the menu's config job waits
    program_sync_flag(c);                         // a hooks core's program is what its slot holds
    if (d->needs_program && !c->program_loaded) {
        return BOOT_WAITING_PROGRAM;
    }
    // step 7
    if (release_core(c, msg, sizeof(msg))) {
        return BOOT_WAITING_PROGRAM;              // a bitstream that is not this core's: held
    }
    return BOOT_RUNNING;
}

static int reload(CoreCtx *c, char *msg, int msglen, bool rescan, bool cold = false, bool partial = false);

// T154, T180 D4: a reset, a reload and a restart come after the media: everything pending for a writable medium is written back first (media_writeback).
// A write-back that fails stops the action, the medium stays mounted and the reason is the answer (no silent loss).
static int flush_first(CoreCtx *c, WbWhy why, char *msg, int msglen)
{
    if (media_writeback(c, why, msg, msglen)) {
        printf("[core] write-back failed, the action stops: %s\n", msg);
        return 1;
    }
    return 0;
}

int boot_cold_reset(CoreCtx *c, char *msg, int msglen)
{
    if (c->media_restoring) {
        boot_apply_settings(c, false);            // T180 D2: a mount that wants a reset gets its reset-time items; the machine is held and released once by the caller
        return 0;
    }
    if (flush_first(c, WB_WHY_RESET, msg, msglen)) {
        return 1;
    }
    const CoreDesc *d = c->desc;
    if (need_program(c, msg, msglen)) {
        return 1;                                 // nothing to run yet: the machine stays as it is
    }
    if (d->romset && romset_stale(c)) {
        return reload(c, msg, msglen, false);     // the choice names another file than the one in the window (reload_on_change)
    }
    if (d->rom_key && d->rom_key(c) != c->rom_key_loaded) {
        return reload(c, msg, msglen, false);     // T216 D16: a setting that chooses the ROM files changed: the ROMs of the new choice go in, as "Reload ROMs, reset"
    }
    printf("[core] cold reset\n");
    c->paused = false;                            // a reset runs the machine
    d->init(c, msg, msglen);                      // hold
    boot_apply_settings(c, false);                // the reset-time items go in while the core is held
    c->io->delay_ms(d->reset_ms);
    return release_core(c, msg, msglen);
}

int boot_reload(CoreCtx *c, char *msg, int msglen)
{
    if (flush_first(c, WB_WHY_RESET, msg, msglen)) {
        return 1;
    }
    return reload(c, msg, msglen, true);
}

int boot_restart(CoreCtx *c, char *msg, int msglen)
{
    if (flush_first(c, WB_WHY_CORE, msg, msglen)) {
        return 1;
    }
    if (need_program(c, msg, msglen)) {
        return 1;                                 // nothing to restart yet: the machine stays as it is
    }
    if (reload_is_dfx(c)) {
        return reload(c, msg, msglen, true, true, true);   // "Reload core": the partial bitstream loaded again (T104 5.14)
    }
    if (c->desc->cold_start) {
        int rc = c->desc->cold_start(c, msg, msglen);      // a flat build: the core's own cold start, then the same sequence
        if (rc) {
            return rc;
        }
    }
    return reload(c, msg, msglen, true, true);
}

// The machine RAM to zero, through the RAM window (the machine is held); in the window's memory-only mode when the core asks for it (T228 R17).
static void clear_machine_ram(CoreCtx *c)
{
    static const uint8_t zero[4096] = { 0 };
    if (c->desc->cold_ram_only) {
        c->io->ram_memonly(true);
    }
    for (uint32_t a = 0; a < c->desc->cold_ram_bytes; a += sizeof(zero)) {
        uint32_t n = c->desc->cold_ram_bytes - a;
        c->io->ram_write(a, zero, n < sizeof(zero) ? n : (uint32_t)sizeof(zero));
    }
    if (c->desc->cold_ram_only) {
        c->io->ram_memonly(false);
    }
}

// After a partial bitstream every flip-flop and block RAM of the core is at its configuration value: what the start wrote into the registers is
// gone. The libraries that keep a copy of it write it again (the drive, the window and sector media, the picture window).
static void after_partial(CoreCtx *c)
{
    OpRegistry *reg = ops_of(c);
    if (reg && reg->find_op("drive.resync")) {
        OpResult r;
        ops_call(c, "drive.resync", 0, 0, &r);
    }
    engines_after_reload(c);
}

static bool reg_has_after_roms(CoreCtx *c)
{
    OpRegistry *reg = ops_of(c);
    return reg && reg->find_op("machine.after_roms");
}

static int reload(CoreCtx *c, char *msg, int msglen, bool rescan, bool cold, bool partial)
{
    const CoreDesc *d = c->desc;
    RomResult res[ROMS_MAX];
    RomStatus st = scan_roms(c, res, msg, msglen);
    if (st == ROM_FOUND && d->romset && rescan) {
        st = romset_scan(c, msg, msglen);
    }
    if (st != ROM_FOUND) {
        return 1;                                 // the machine keeps running; msg says what is missing
    }
    CorInfo ci;
    if (partial && partial_check(c, &ci, msg, msglen)) {
        return 1;                                 // nothing touched: the machine keeps running
    }
    d->init(c, msg, msglen);                      // hold
    if (partial) {
        if (partial_stream(c, &ci, msg, msglen)) {
            return 1;
        }
        d->init(c, msg, msglen);                  // the core is new: held again, then what the start puts into it
        after_partial(c);
        if (c->video) {
            c->video->init();                     // the frame buffers black, FB_BASE / FB_STRIDE told to the core
        }
    }
    if (d->romset && c->started) {
        romset_clear(c);                          // a cold start: no leftovers in chip, slow and fast RAM
    }
    if (cold && d->cold_ram_bytes) {
        clear_machine_ram(c);
    }
    int rc = boot_put_roms(c, res, msg, msglen);
    if (rc) {
        return rc;                                // held, with the ROMs half in: the menu stays up and says so
    }
    if (reg_has_after_roms(c)) {
        OpResult ar;
        ops_call(c, "machine.after_roms", 0, 0, &ar);   // the ROM files the person chose go over the built-in ones
    }
    boot_apply_settings(c, cold);                 // a restart writes every setting, the live ones too, as the start does
    c->io->delay_ms(d->reset_ms);
    return release_core(c, msg, msglen);
}

int boot_warm_reset(CoreCtx *c, char *msg, int msglen)
{
    if (c->media_restoring) {
        return boot_cold_reset(c, msg, msglen);
    }
    if (flush_first(c, WB_WHY_RESET, msg, msglen)) {
        return 1;
    }
    if (need_program(c, msg, msglen)) {
        return 1;
    }
    if (c->desc->warm_reset) {
        c->desc->warm_reset(c, msg, msglen);
        return 0;
    }
    return boot_cold_reset(c, msg, msglen);
}

// base 3.3 (svc_board.h): a library puts back the ROM of one role of the descriptor, by the put operation that role names
static const ArgSpec put_builtin_args[] = { ARG_STRING("put_op", 63) };
static int op_put_builtin_rom(CoreCtx *c, const OpArgs &a, OpOut &o)
{
    return boot_put_builtin_rom(c, a.s(0), o.msg, o.msglen) ? OPE_FAILED : OPE_OK;
}

void boot_register(OpRegistry &r)
{
    r.add_op("machine.warm_reset", 0, 0, op_hook<boot_warm_reset>);
    r.add_op("machine.cold_reset", 0, 0, op_hook<boot_cold_reset>);
    r.add_op("machine.reload_roms", 0, 0, op_hook<boot_reload>);
    r.add_op("machine.restart", 0, 0, op_hook<boot_restart>);
    r.add_op("machine.put_builtin_rom", put_builtin_args, 1, op_put_builtin_rom);
}
