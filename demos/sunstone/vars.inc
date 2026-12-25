; Sunstone variables. They live at the start of DRAM so code reaches them as
; [r10],NAME-DRAM with r10:r11 holding 0x100000. SAVEBLK..SAVEEND is the part
; of the game written to SAVE.DAT, followed by the world map.
.section DRAM
FRAME: .word 0
BANK: .word 0
GSTATE: .word 0
STATE_T: .word 0
RNG: .word 0x5a17
; input
HELD: .word 0
EDGES: .word 0
PREVJOY: .word 0
PREVHELD: .word 0
; the current area and screen
AREA: .word 0
AKIND: .word 0
AREAW: .word 0
AREAH: .word 0
AREASW: .word 0
AREASH: .word 0
ASCRINFO: .word 0
ATTRP: .word 0
SCRX: .word 0
SCRY: .word 0
SCRIDX: .word 0
SCRBASE: .word 0
BGX: .word 0
BGY: .word 0
; screen scroll between screens
SCROLLDX: .word 0
SCROLLDY: .word 0
SCROLLN: .word 0
; area change
NEXTAREA: .word 0
NEXTSCR: .word 0
NEXTX: .word 0
NEXTY: .word 0
NEXTDIR: .word 0
; the hero
HX: .word 0
HY: .word 0
HDIR: .word 0
HANIM: .word 0
HATK: .word 0
HHURT: .word 0
HKX: .word 0
HKY: .word 0
HKT: .word 0
HPUSH: .word 0
HMOVED: .word 0
HHOLD: .word 0
HHOLDF: .word 0
; room state
ALIVE: .word 0
SPAWNED: .word 0
ROOMSP: .word 0
ROOMPAR: .word 0
ROOMFLAG: .word 0
CLEARDONE: .word 0
; dialog
DLGP: .word 0
DLGN: .word 0
DLGROW: .word 0
DLGCOL: .word 0
DLGT: .word 0
MSGT: .word 0
; menus
MENUSEL: .word 0
TITLESEL: .word 0
HASSAVE: .word 0
HUDDIRTY: .word 1
; sound
MPA: .word 0
MPB: .word 0
MTA: .word 0
MTB: .word 0
MTRACK: .word 0xFFFF
JPTR: .word 0
JT: .word 0
SFXT: .word 0
LOWBEEP: .word 0
; scratch for the hero and areas
HUSE: .word 0
BLOCKX: .word 0
BLOCKY: .word 0
BLOCKT: .word 0
HHOLDT: .word 0
SCROLLX0: .word 0
SCROLLY0: .word 0
SCROLLX1: .word 0
SCROLLY1: .word 0
SCRREC: .word 0
AMAPLO: .word 0
ANUM: .word 0
LISTP: .word 0
SPRCNT: .word 0
SHOTP: .word 0
HITS: .word 0
BOSSP: .word 0
SPRP: .word 0
MSA: .word 0
MSB: .word 0
SFXF: .word 0
SFXD: .word 0
AMUSIC: .word 0
BOXL: .word 0
BOXT: .word 0
BOXR: .word 0
BOXB: .word 0
; misc
SHAKE: .word 0
TMP0: .word 0
TMP1: .word 0
TMP2: .word 0
TMP3: .word 0
NAMEBUF: .word 0,0,0,0,0,0,0,0

; ------------------------------------------------------------ saved game
SAVEBLK:
MAGIC: .word 0
HP: .word 6
HPMAX: .word 6
GEMS: .word 0
NKEYS: .word 0
BOMBS: .word 0
POTIONS: .word 0
ITEMS: .word 0
BSEL: .word 0
SHARDS: .word 0
RESPAREA: .word 0
RESPSCR: .word 0
RESPX: .word 0
RESPY: .word 0
RETSCR: .word 0
RETX: .word 0
RETY: .word 0
DEATHS: .word 0
WON: .word 0
; per-screen flags: bit 0 cleared, 1 key taken, 2 item taken, 3 visited
ROOMST: .byte 0
.org ROOMST+768
SAVEEND:
.equ SAVEBYTES,SAVEEND-SAVEBLK

; ------------------------------------------------------------ entities
.equ NENT,24
.equ ESIZE,32
ENTS: .byte 0
.org ENTS+NENT*ESIZE
