#include "doomkeys.h"

#include "doomgeneric.h"
#include "i_system.h"
#include "ncapi.h"
#include "types.h"
#include <ctype.h>
#include <fcntl.h>
#include <notcurses/nckeys.h>
#include <notcurses/notcurses.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

// static int debug;
static struct notcurses *nc = NULL;
static struct ncplane *stdplane = NULL;
static Stamp *viewport = NULL;
static int s_Screen = 0;
static ui pxx = 0, pxy = 0, cX = 0, cY = 0, w = DOOMGENERIC_RESX,
          h = DOOMGENERIC_RESY, cW, cH;
static FrameBuffer fb = {.buf = NULL,
                         .dim = {.y = DOOMGENERIC_RESY, .x = DOOMGENERIC_RESX}};

#define KEYQUEUE_SIZE 16

static unsigned short s_KeyQueue[KEYQUEUE_SIZE];
static unsigned int s_KeyQueueWriteIndex = 0;
static unsigned int s_KeyQueueReadIndex = 0;

static unsigned char convertToDoomKey(uint32_t key) {
  /* cheap wasd movement */
  switch (key) {
  case NCKEY_RETURN:
    key = KEY_ENTER;
    break;
  case NCKEY_ESC:
    key = KEY_ESCAPE;
    break;
  case 'a':
  case NCKEY_LEFT:
    key = KEY_LEFTARROW;
    break;
  case 'd':
  case NCKEY_RIGHT:
    key = KEY_RIGHTARROW;
    break;
  case 'w':
  case NCKEY_UP:
    key = KEY_UPARROW;
    break;
  case 's':
  case NCKEY_DOWN:
    key = KEY_DOWNARROW;
    break;
  case 'j':
  case NCKEY_LCTRL:
  case NCKEY_RCTRL:
    key = KEY_FIRE;
    break;
  case NCKEY_SPACE:
    key = KEY_USE;
    break;
  case NCKEY_LSHIFT:
  case NCKEY_RSHIFT:
    key = KEY_RSHIFT;
    break;
  default:
    key = tolower(key);
    break;
  }

  return key;
}

static void addKeyToQueue(int pressed, ncinput *ni) {
  unsigned char key = convertToDoomKey(ni->id);

  unsigned short keyData = (pressed << 8) | key;

  s_KeyQueue[s_KeyQueueWriteIndex] = keyData;
  s_KeyQueueWriteIndex++;
  s_KeyQueueWriteIndex %= KEYQUEUE_SIZE;
}

void DG_clean_exit() {
  // write(debug, "clean_exit\n", 11);
  if (fb.buf != NULL) {
    free(fb.buf);
    fb.buf = NULL;
  }
  if (viewport != NULL) {
    free_stamp(viewport);
    viewport = NULL;
  }
  if (nc != NULL) {
    notcurses_stop(nc);
    nc = NULL;
  }
}

void DG_Init() {
  // write(debug, "DG_Init\n", 8);

  memset(s_KeyQueue, 0, KEYQUEUE_SIZE * sizeof(unsigned short));

  nc = init();
  if (nc == NULL)
    goto ret;

  stdplane = stdplane_util(nc, &pxy, &pxx, &cY, &cX);
  if (stdplane == NULL)
    goto ret;
  cW = w / cX;
  cH = h / cY;

  fb.buf = malloc(sizeof(uint32_t) * h * w);
  if (fb.buf == NULL)
    goto ret;

  viewport = stamp(stdplane, &fb, v2(0), V2(cY, cX));
  if (viewport == NULL)
    goto ret;

  blit_stamp(nc, viewport);
  notcurses_render(nc);
  return;

ret:
  DG_clean_exit();
}

void DG_DrawFrame() {
  ncinput ni;
  if (nc && stdplane && viewport && fb.buf) {
    while (notcurses_get_nblock(nc, &ni) > 0) {
      if (ni.evtype == NCTYPE_PRESS) {
        addKeyToQueue(1, &ni);
      } else if (ni.evtype == NCTYPE_RELEASE) {
        addKeyToQueue(0, &ni);
      }
    }
    for (ui _y = 0; _y < h; _y++) {
      for (ui _x = 0; _x < w; _x++) {
        uint32_t color = DG_ScreenBuffer[_x + _y * w];
        unsigned char r = ((color & 0x00FF0000) >> 16);
        unsigned char g = ((color & 0x0000FF00) >> 8);
        unsigned char b = ((color & 0x000000FF));
        fb.buf[_x + _y * w] = (0xFF << 24) | (b << 16) | (g << 8) | (r);
      }
    }
    replace_stamp_buffer(viewport, &fb);
    blit_stamp(nc, viewport);
    notcurses_render(nc);
  }
}

void DG_SleepMs(uint32_t ms) { usleep(ms * 1000); }

uint32_t DG_GetTicksMs() {
  struct timeval tp;
  struct timezone tzp;

  gettimeofday(&tp, &tzp);

  return (tp.tv_sec * 1000) + (tp.tv_usec / 1000); /* return milliseconds */
}

int DG_GetKey(int *pressed, unsigned char *doomKey) {
  if (s_KeyQueueReadIndex == s_KeyQueueWriteIndex) {
    // key queue is empty
    return 0;
  } else {
    unsigned short keyData = s_KeyQueue[s_KeyQueueReadIndex];
    s_KeyQueueReadIndex++;
    s_KeyQueueReadIndex %= KEYQUEUE_SIZE;

    *pressed = keyData >> 8;
    *doomKey = keyData & 0xFF;

    return 1;
  }
}

void DG_SetWindowTitle(const char *title) {}

int main(int argc, char **argv) {
  // debug = open("./fif", O_WRONLY);
  I_AtExit(DG_clean_exit, true);
  doomgeneric_Create(argc, argv);
  I_AtExit(DG_clean_exit, true);

  while (1) {
    doomgeneric_Tick();
  }

  DG_clean_exit();
  return 0;
}
