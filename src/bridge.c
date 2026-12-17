// Мост между C-кодом Doom и модом
#include "doomstat.h"
#include "d_event.h"
#include "sounds.h"
#include "w_wad.h"
#include "z_zone.h"
#include "g_game.h"
#include "p_saveg.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern char* savegamedir;

void sfx_start(int ch, const void* data, int len, int vol, int sep);
void sfx_params(int ch, int vol, int sep);
void sfx_stop(int ch);
int sfx_playing(int ch);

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
// клавиша следующего/предыдущего оружия, которое есть у игрока
int gddoom_weapon_key(int dir) {
    static const int slot[NUMWEAPONS] = {1, 2, 3, 4, 5, 6, 7, 1, 3};
    player_t* p = &players[consoleplayer];
    int owned[8] = {0};
    for (int w = 0; w < NUMWEAPONS; w++)
        if (p->weaponowned[w]) owned[slot[w]] = 1;
    int cur = p->readyweapon < NUMWEAPONS ? slot[p->readyweapon] : 2;
    for (int i = 1; i < 7; i++) {
        int s = (cur - 1 + dir * i + 14) % 7 + 1;
        if (owned[s]) return '0' + s;
    }
    return 0;
}
void gddoom_set_save_dir(const char* dir) { savegamedir = strdup(dir); }

// быстрое сохранение и загрузка, слот 1
int gddoom_save(void) {
    if (gamestate != GS_LEVEL || !usergame || players[consoleplayer].playerstate != PST_LIVE)
        return 0;
    G_SaveGame(0, "QUICK SAVE");
    return 1;
}
int gddoom_load(void) {
    char* name = P_SaveGameFile(0);
    FILE* f = fopen(name, "rb");
    if (!f) return 0;
    fclose(f);
    G_LoadGame(name);
    return 1;
}
int gddoom_in_menu(void) { return menuactive ? 1 : 0; }

// сюда перенаправлены вызовы из s_sound.c
int gd_GetSfxLumpNum(sfxinfo_t* sfx) {
    char name[16];
    if (sfx->link) sfx = sfx->link;
    snprintf(name, sizeof(name), "ds%s", sfx->name);
    return W_CheckNumForName(name);
}
int gd_StartSound(sfxinfo_t* sfx, int ch, int vol, int sep) {
    int lump = sfx->lumpnum;
    if (lump >= 0)
        sfx_start(ch, W_CacheLumpNum(lump, PU_STATIC), W_LumpLength(lump), vol, sep);
    return ch;
}
void gd_UpdateSoundParams(int ch, int vol, int sep) { sfx_params(ch, vol, sep); }
void gd_StopSound(int ch) { sfx_stop(ch); }
boolean gd_SoundIsPlaying(int ch) { return sfx_playing(ch); }

void* gd_RegisterSong(void* data, int len) { mus_load(data, len); return data; }
void gd_UnRegisterSong(void* h) { (void)h; }
void gd_PlaySong(void* h, boolean looping) { (void)h; mus_play(looping ? 1 : 0); }
void gd_StopSong(void) { mus_stop(); }
void gd_PauseSong(void) { mus_pause(1); }
void gd_ResumeSong(void) { mus_pause(0); }
void gd_SetMusicVolume(int v) { mus_volume(v); }
