#ifndef DSFL_APP_H
#define DSFL_APP_H

#include <stdint.h>
#include "engine.h"
#include "browser.h"
#include "mixer.h"

typedef enum { VIEW_PLAYLIST = 0, VIEW_RACK, VIEW_PIANO, VIEW_MIXER, VIEW_BROWSER, VIEW_PADS, VIEW_COUNT } View;

typedef enum {
    P_BPM = 0,
    P_SWING,
    P_CH_VOL,
    P_CH_PAN,
    P_CH_PITCH,
    P_CH_FX,
    P_PAT_LEN,
    P_NOTE_VEL,
    P_NOTE_LEN,
    P_SNAP,
    P_MIX_VOL,
    P_MIX_PAN,
    P_MIX_SEND,
    P_DLY_TIME,
    P_DLY_FB,
    P_CLIP_THRES,
    P_CLIP_POST,
    P_PRESET,
    P_SYN0,
    P_EQ_LO = P_SYN0 + SP_COUNT,
    P_EQ_MID,
    P_EQ_HI,
    P_MIX_REV,
    P_REV_SIZE,
    P_REV_DAMP,
    P_CH_DRIVE,
    P_CH_FINE,
    P_MIX_DUCK,
    P_MIX_DUCK_AMT,
    P_MIX_DUCK_REL,
    P_COUNT
} Param;

#define MAX_VIEW_PARAMS 16

typedef struct {
    int down, held, rep;
    int touching, tdown, tup;
    int tx, ty;
    int startX, startY;
    int frames;
} Input;

typedef struct {
    Project proj;
    Transport tr;
    View view;
    int sel;
    int param;
    int brush;
    char status[64];
    int statusTimer;
    uint8_t flash[DSFL_CHANNELS];
    uint8_t seenTrig[DSFL_CHANNELS];
    int cpu, clipLed;
    uint16_t peaks[MIX_TRACKS][2];
    int dirtyBot, dirtyTop;
    int dirtyBar;
    int headDirty;
    int touchHeld;
    uint32_t frameNo;
    int prTapNote;
    uint32_t prTapFrame;

    int rackScroll;
    int rackPage;
    int graphMode;
    int fxEdit;
    int stepEd, stepCh, stepIdx;
    uint16_t rackCells[8];
    uint8_t rackBtns;
    int rackHead;
    int rackHeadDrawn;
    uint8_t rackVols;
    uint16_t mixStrips;
    int mixMeters;

    int prLowKey;
    int prPage;
    int prSnap;
    int prLastLen;
    int prSel;
    int prTool;
    uint8_t prMark[DSFL_MAX_NOTES];
    int prMarks;
    int prBoxY0, prBoxY1, prGroupDT, prGroupDK, prMarkToggle;

    int plScroll;
    int plBrush;
    int plSel;
    int plTool;
    int plCurT, plCurBar;
    int plFocus;
    int plGhostDX, plGhostDY;
    int plMoved;

    int padRec;
    uint32_t recPass[DSFL_CHANNELS];
    int padRepeat;
    int padHeld;
    int padKey;
    uint32_t padSlot;
    int padBank;
    int padLastStep, padLastCh;
    int padMode;
    int chKey, chScale, chType, chOct;
    int chHeld, chN;
    int8_t chSemis[5];
    int16_t chNote[5];
    int chStart;
    int xyX, xyY, xyLatch, xyRes, xyActive;

    int mixSel;

    Browser br;
    char lastBrowseDir[DSFL_PATH_MAX];
    int brScroll;
    char brPreview[DSFL_PATH_MAX + 16];
    char brInfo[64];

    int tweak;
    int twParam, twStart;
    int twPreview;
    int picker;
    int plugOpen;
    int dd, ddX, ddY, ddW, ddScroll, ddDrag, ddFresh, ddDirty;
    int fileOpen, fileSel;
    int menuTab, helpPage, helpMore;
    int setMetro, setAutosave, setKnob;
    uint32_t lastAutosave;
    int vibX, vibDir, vibEnergy;
    char projFile[40];
    int fileScroll, fileConfirm;
    uint32_t fileTapAt;
    int plBrushAudio;
    int brTarget;
    int brKits;
    int brKitsSet;
    int followLock;
    int brKitN;
    int fileTpl, tplSel, tplScroll;
    int setSkin, setVis;
    int lookRole;
    int helpMods;
    int drawing, drawIdx, drawVal, drawDirty;
    int shareOpen;
    int webOpen;
    char sharePath[DSFL_PATH_MAX];
    int tut, tutStep, tutMenu;
    uint32_t tutFrame;
    int tutSaved, tutExported;
    int kbOpen, kbTarget, kbIdx, kbShift;
    char kbBuf[16];
    int setCountIn;
    int ddCh;
    int chopSel;
    int chopHear;
    int waveDirty;
    int presetPend, presetPendT;
    int padSlicer, padHit;
    uint16_t padDirty;
    int undoStale;

    int drag;
    int dragA, dragB, dragC;
    int hint;
} App;

void app_status(App *a, const char *msg);
void app_lock(void);
void app_unlock(void);

#endif
