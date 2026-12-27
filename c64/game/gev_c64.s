;
;  gev_c64.s - the slot of the rare game events' file (gameev64.c
;  GEV_LOAD; the file gameevr64.c's overlay, tools/mkgev.sh, its first
;  bytes a jmp to gev_rare).
;
;  SOLARSYS (GEV_SLOT): the bitmap after the loader's save ($E300): the
;  view is drawn anew after it (main_solarsys.c).  HYPER: the RAM under
;  the KERNAL after its code there (hyper.cfg GEVSLOT, GEV_SIZE bytes:
;  ld65 checks they fit).
;
        .export _gev_slot

.ifdef GEV_SLOT
_gev_slot = GEV_SLOT
.else
        .segment "GEVSLOT"
_gev_slot:
        .res GEV_SIZE
.endif
