# shellcheck shell=bash
# The host application built natively (T236 D12): the sources, defines and include path of tests/hostapp/render/run.sh and tools/menusim/run.sh --host.
# Sourced with ROOT set. hostapp_srcs fills HOST_SRCS with every source of the build but the four a negative control of the bench replaces (hostui.cc,
# discover.cc, cfw.cc, cfwicon.cc) and the program itself; HC_SRC, HCF_SRC, HCR_SRC, HCW_SRC and HCU_SRC, when set, replace their file.
H="$ROOT/host/app/lib"; HB="$ROOT/coreapp/src"
ULT="${ULTIMATE_SW:-$ROOT/vendor/gideon/software}"   # ULTIMATE_SW points at another copy
L="$ULT/lvgl"
CORE="$ULT"
# T239.6 S1: the host's menu record ([app] record of host/app/sdk.toml) and the maxima of its [sizes], made as the board's link makes them (tools/app_build.py apprec and sizes):
# apprec.c is a source of the build, appsizes.h is -include of every compile. One directory per tree, a file written only when its content changes (a test's key does not move).
HOSTREC_DIR="$ROOT/.ci/hostrec"
python3 -I "$ROOT/tools/app_build.py" sizes "$ROOT/host/app/sdk.toml" "$HOSTREC_DIR"
python3 -I "$ROOT/tools/app_build.py" apprec "$ROOT/host/app/sdk.toml" "$HOSTREC_DIR" --maps "$ROOT/app/sdkpkg/maps" > /dev/null
HOST_DEFS="-std=gnu++14 -w -DHOSTUI_RENDER_TEST -DVIDEOMODE_NO_BOARD=1 -DWEBUI_NO_BOARD=1 -DLV_CONF_INCLUDE_SIMPLE -include $HOSTREC_DIR/appsizes.h"
# host-app/software/system comes before $CORE/system: its iomap.h and u2p.h take IOBASE and U2P_IO_BASE from hostio.h (T239.3 V-3b); the vendor copy keeps Gideon's defaults and no build reads it
# host-app/software/io/c64 comes before the vendor copy's: its keyboard.h has the keys we added (T192.4 KEY_CBM_SPACE), as the board's build and the unit tests read it
# after the directory of lv_conf.h and the bench's stub directory, which the caller puts first
HOST_INCS="-I$H -I$HB -iquote $L -I$ROOT/app/view -I$ROOT/uicore -I$ROOT/coreapp/src -I$ROOT/app/edit -I$ROOT/tests -I$ROOT/app/video -I$ROOT/host-app/software/io/c64 -I$CORE/io/c64 -I$CORE/components -I$ROOT/host-app/software/system -I$CORE/system -I$ROOT/host-app/software/filesystem -I$CORE/io/flash"

hostapp_srcs() {
  HOST_SRCS="$ROOT/app/view/trxview.cc $ROOT/app/view/trxbrowse.cc $ROOT/app/view/trxpick.cc $ROOT/app/video/videomode.cc $ROOT/app/video/edid.cc $ROOT/coreapp/src/picmodes.cc $HB/hostvideo.cc ${HC_SRC:-$H/host_core.cc} ${HCF_SRC:-$H/host_core_flow.cc} ${HCR_SRC:-$H/host_core_flow_restore.cc} $H/host_core_flow_convert.cc $H/host_core_flow_patch.cc $H/host_core_flow_esp.cc $H/host_core_flow_fileops.cc $H/host_core_flow_wifi.cc $H/host_core_flow_format.cc $H/host_core_nav.cc $H/host_core_cm.cc $H/host_core_cfgov.cc $H/host_core_txp.cc $H/host_core_txp_page.cc $H/host_core_txp_io.cc $H/txp.cc $HB/configlist.cc ${HCW_SRC:-$H/host_core_rows.cc} ${HCU_SRC:-$H/host_core_ui.cc} $H/host_core_model.cc $H/hostdecl.cc $H/hostdomain.cc $H/startfile.cc $ROOT/uicore/uic_json.cc $ROOT/uicore/uic_sha.cc $ROOT/uicore/uic_svc.cc $ROOT/uicore/uic_net.cc $H/webui.cc $H/hostreport.cc $H/hostreport_live.cc $HB/bugreport.cc $HB/cor.cc $H/directboot.cc $HB/bootcfg.cc $H/menusnap.cc $H/menurows.cc $HB/fileops.cc $H/coremaint.cc $ROOT/app/edit/lineedit.cc $H/startcheck.cc $HB/handover.cc $HB/sha256.c $H/fmtconfirm.cc $HB/mediaui.cc $HB/mediasniff.cc $H/fwknown.cc $H/fwconvert.cc $H/fwrestore.cc $H/flashfw.cc $H/fwconfirm.cc $H/txu.cc $H/guard.cc $H/host_core_flow_guard.cc $H/espinspect.cc $H/espflash.cc $H/host_core_flow_zip.cc $ROOT/coreapp/src/appindex.cc $ROOT/coreapp/src/libload.cc $ROOT/coreapp/src/libscan.cc $ROOT/coreapp/src/libmenu.cc $ROOT/coreapp/src/descrec.cc $ROOT/coreapp/src/overlay.cc $ROOT/coreapp/src/ops.cc $ROOT/coreapp/src/corefolder.cc $H/host_core_wiz.cc $H/wizard.cc $HB/tour.cc $HB/cfgfile.cc $ROOT/tests/hostapp/hostlibslot.cc $HB/coach.cc $HB/wizpanel.cc"
  # T239.6 S1 (PLAN section 8.2): the host files pre-registered in the library bootmenu of host/app/sdk.toml, and the record
  HOST_SRCS="$HOST_SRCS $H/bootstart.cc $H/hostlist_browse.cc $H/hostlist_menu.cc $H/hostlist_net.cc $H/hostlist_set.cc $H/hostmodal.cc $H/hostmodal_pick.cc $H/hostmodal_wiz.cc $H/hostops.cc $H/hostrec.cc $H/hoststates.cc $HOSTREC_DIR/apprec.c"
}
