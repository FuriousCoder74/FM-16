; Apex Circuit variables. All live in the first 32 KiB of DRAM so code can
; reach them as [r10],NAME-DRAM with r10:r11 holding 0x100000.
.section DRAM
FRAME: .word 0
STATE: .word 0
STATE_T: .word 0
GMODE: .word 0
BANK: .word 0
PAUSED: .word 0
; player
CAMZ: .word 0
CAMF: .word 0
SPEED: .word 0
PX: .word 0
GEAR: .word 0
DRIFT: .word 0
CURVP: .word 0
OFFROAD: .word 0
CRASH_T: .word 0
PZ: .word 0
PLAP: .word 0
; input
INPUT: .word 0
EDGES: .word 0
PREVJOY: .word 0
; race
TIME: .word 0
LAPT: .word 0
QTIME: .word 0
GRID: .word 0
POS: .word 0
SCORE: .word 0
DISTACC: .word 0
TOP: .word 2000
TOPCHK: .word 0
; scenery
BGX: .word 0
RNG: .word 0x2b67
; messages
MSG: .word 0
MSGDIRTY: .word 0
MSGBLINK: .word 0
MSG_T: .word 0
MSGTXT: .word 0,0,0,0,0,0,0,0,0,0
; sound
ENGINE: .word 0
SKID: .word 0
JPTR: .word 0
JT: .word 0
; rivals, seven of each
NRIV: .word 0
RZ: .word 0,0,0,0,0,0,0
RF: .word 0,0,0,0,0,0,0
RSPD: .word 0,0,0,0,0,0,0
RLAT: .word 0,0,0,0,0,0,0
RTGT: .word 0,0,0,0,0,0,0
RLAP: .word 0,0,0,0,0,0,0
RBASE: .word 0,0,0,0,0,0,0
RTIMER: .word 0,0,0,0,0,0,0
RAHEAD: .word 0,0,0,0,0,0,0
RLIV: .word 0,0,0,0,0,0,0
; road builder scratch
LPXI: .word 0
LPXF: .word 0
LFLO: .word 0
LSLOPE: .word 0
LXLO: .word 0
LXHI: .word 0
; projection scratch
PJD: .word 0
PJL: .word 0
PJT: .word 0
PJDY: .word 0
PJX: .word 0
PJY: .word 0
OD: .word 0
OLAT: .word 0
PIDX: .word 0
PCNT: .word 0
PMIR: .word 0
; hud scratch
LISTP: .word 0
TCOL: .word 0
TSRC: .word 0
NUMBUF: .word 0,0,0,0,0,0
; sprite candidates
NCAND: .word 0
NMAT: .word 0
SPRCNT: .word 4
SORTI: .word 0
SORTV: .word 0
SORTK: .word 0
CK:
.org CK+2*NSCENE
CFLAGS:
.org CFLAGS+2*NSCENE
CANDX:
.org CANDX+2*NSCENE
CANDY:
.org CANDY+2*NSCENE
CALO:
.org CALO+2*NSCENE
CAHI:
.org CAHI+2*NSCENE
CMATD:
.org CMATD+2*NSCENE
ORDER:
.org ORDER+2*NSCENE
; road center offset in texels for each screen line, indexed by dy*2
XT:
.org XT+2*(DY_MAX+16)
SCOREFILE: .string "SCORES.DAT\0\0"
