// T294 D6, D7: the host's setup state in host.cfg and the items the setup wizard reads and sets there. The board side is hostsetup_board.cc (a ConfigStore
// [Setup], as hostvideo_board.cc keeps [Video]); the render bench and the menu simulator bring their own (tests/hostapp/host_rig.h).
#ifndef HOST_HOSTSETUP_H
#define HOST_HOSTSETUP_H

// D6, D9, D20: true while host.cfg says [Setup] Wizard = new - written by the boot that made the file (a new installation, any kind of boot) - or, T299 S2,
// update; kept until hs_wizard_mark lands. A host.cfg without [Setup] reads none until the boot's version check (T299 D15.1, hostsetup_board.cc) has made it update. The updater writes update (T299 D15: hs_wizard_mark_update after a .txu, and
// update_trx.cc after an update package).
bool hs_wizard_due(void);
// T299 P1: the occasion that is due (tour.h TO_NEW, TO_UPDATE), 0 none; read it before hs_wizard_mark.
int hs_wizard_occasion(void);
// Writes the mark ([Setup] Wizard = none): the wizard does not come by itself again. False when the write did not land (host.cfg full, or the write
// failed): the caller then takes no first start, else the wizard would replace the auto core at every power-on (review S1).
bool hs_wizard_mark(void);
// T299 D15: writes [Setup] Wizard = update: the next start plays the update flow once. The host's .txu install calls it after the write was verified. False when
// the write did not land.
bool hs_wizard_mark_update(void);

// D7: the label of the item `item` of the host's store `section` (host.cfg [section]), as the file shows it; false when the host has no such choice item.
bool hs_item_get(const char *section, const char *item, char *out, int cap);
// Sets it to the value labelled `label` and writes host.cfg; false when the host has no such item or the item no such value.
bool hs_item_set(const char *section, const char *item, const char *label);

// T297 D16: host.cfg [Start] Core program - where an own large core's application is started from. False: "SD card" (the default; 0.3.1's way: the first start of a core
// writes only its bitstream to the flash, the start hands over from here). True: "Flash" (the application goes into the flash too and the start goes through the one-shot
// record and the power cycle). A stock firmware takes the flash way whatever this says (T290).
bool hs_app_flash(void);
// Sets it and writes host.cfg; false when the write did not land.
bool hs_app_flash_set(bool flash);

#endif
