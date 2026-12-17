// Мост между C-кодом Doom и модом
#include "doomstat.h"
#include "d_event.h"

void mus_load(const void* data, int len);
void mus_play(int loop);
void mus_stop(void);
void mus_pause(int paused);
void mus_volume(int volume);

void gddoom_turn(int dx) {
    event_t ev = {0};
    ev.type = ev_mouse;
    ev.data2 = dx;
    D_PostEvent(&ev);
}
int gddoom_in_menu(void) { return menuactive ? 1 : 0; }

// сюда перенаправлены вызовы из s_sound.c
void* gd_RegisterSong(void* data, int len) { mus_load(data, len); return data; }
void gd_UnRegisterSong(void* h) { (void)h; }
void gd_PlaySong(void* h, boolean looping) { (void)h; mus_play(looping ? 1 : 0); }
void gd_StopSong(void) { mus_stop(); }
void gd_PauseSong(void) { mus_pause(1); }
void gd_ResumeSong(void) { mus_pause(0); }
void gd_SetMusicVolume(int v) { mus_volume(v); }
