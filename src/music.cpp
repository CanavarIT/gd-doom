// Простой синтезатор формата MUS, звук идёт через FMOD игры
#include <Geode/Geode.hpp>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>
#include "music.hpp"

namespace {
constexpr int RATE = 44100;
struct Voice { bool on = false, held = false; int ch = 0, note = 0; float phase = 0, vol = 0, env = 0; };
std::mutex s_lock;
std::vector<uint8_t> s_song;
size_t s_start = 0, s_pos = 0;
bool s_playing = false, s_loop = false, s_paused = false;
int s_wait = 0, s_volume = 64;
float s_chVol[16], s_bend[16], s_lastVel[16];
Voice s_voices[32];
uint32_t s_noise = 1;
struct Sfx { std::vector<uint8_t> data; double pos = 0, step = 0; float left = 0, right = 0; bool on = false; };
Sfx s_sfx[32];
void setPan(Sfx& s, int vol, int sep) {
    float v = vol / 127.f * .6f, r = std::fmax(0.f, std::fmin(1.f, sep / 254.f));
    s.left = v * std::fmin(1.f, 2.f * (1.f - r));
    s.right = v * std::fmin(1.f, 2.f * r);
}
FMOD::Sound* s_sound = nullptr;
FMOD::Channel* s_channel = nullptr;

void rewindSong() {
    s_pos = s_start;
    s_wait = 0;
    for (auto& v : s_voices) v.on = false;
    for (int i = 0; i < 16; i++) { s_chVol[i] = 1.f; s_bend[i] = 0.f; s_lastVel[i] = .8f; }
}
uint8_t next() { return s_pos < s_song.size() ? s_song[s_pos++] : 0x60; }

// читает события до следующей паузы
void step() {
    for (int guard = 0; guard < 512; guard++) {
        uint8_t e = next();
        int type = (e >> 4) & 7, ch = e & 15;
        if (type == 0) {
            int note = next() & 127;
            for (auto& v : s_voices) if (v.on && v.ch == ch && v.note == note) v.held = false;
        } else if (type == 1) {
            int n = next();
            if (n & 128) s_lastVel[ch] = (next() & 127) / 127.f;
            Voice* slot = &s_voices[0];
            for (auto& v : s_voices) {
                if (!v.on) { slot = &v; break; }
                if (v.env < slot->env) slot = &v;
            }
            *slot = {true, true, ch, n & 127, 0.f, s_lastVel[ch], 1.f};
        } else if (type == 2) {
            s_bend[ch] = (next() - 128) / 64.f;
        } else if (type == 3 || type == 7) {
            next();
        } else if (type == 4) {
            int num = next(), val = next();
            if (num == 3) s_chVol[ch] = (val & 127) / 127.f;
        } else if (type == 6) {
            if (s_loop) rewindSong(); else s_playing = false;
            s_wait = RATE / 140;
            return;
        }
        if (e & 128) {
            int delay = 0;
            uint8_t b;
            do { b = next(); delay = delay * 128 + (b & 127); } while ((b & 128) && s_pos < s_song.size());
            s_wait = delay * RATE / 140;
            if (s_wait > 0) return;
        }
    }
    s_wait = RATE / 140;
}

float render() {
    float out = 0;
    for (auto& v : s_voices) {
        if (!v.on) continue;
        float s;
        if (v.ch == 15) { // ударные: шум
            s_noise = s_noise * 1103515245u + 12345u;
            s = ((s_noise >> 16) & 0x7fff) / 16384.f - 1.f;
            v.env *= .9993f;
        } else {
            float freq = 440.f * std::pow(2.f, (v.note - 69 + s_bend[v.ch]) / 12.f);
            v.phase += freq / RATE;
            v.phase -= std::floor(v.phase);
            float tri = 4.f * std::fabs(v.phase - .5f) - 1.f;
            float pulse = v.phase < .25f ? .6f : -.2f;
            s = (tri + pulse) * .6f;
            v.env *= v.held ? .99996f : .998f;
        }
        out += s * v.env * v.vol * s_chVol[v.ch];
        if (v.env < .001f) v.on = false;
    }
    return out;
}

FMOD_RESULT F_CALL fill(FMOD_SOUND*, void* data, unsigned int len) {
    auto out = static_cast<int16_t*>(data);
    std::lock_guard guard(s_lock);
    for (unsigned i = 0; i < len / 4; i++) {
        float s = 0;
        if (s_playing && !s_paused) {
            if (s_wait <= 0) step();
            s_wait--;
            s = render() * .18f * (s_volume / 127.f);
        }
        float l = s, r = s;
        for (auto& fx : s_sfx) {
            if (!fx.on) continue;
            auto at = static_cast<size_t>(fx.pos);
            if (at >= fx.data.size()) { fx.on = false; continue; }
            float v = (fx.data[at] - 128) / 128.f;
            l += v * fx.left;
            r += v * fx.right;
            fx.pos += fx.step;
        }
        out[i * 2] = static_cast<int16_t>(std::fmax(-1.f, std::fmin(1.f, l)) * 32767);
        out[i * 2 + 1] = static_cast<int16_t>(std::fmax(-1.f, std::fmin(1.f, r)) * 32767);
    }
    return FMOD_OK;
}
}

extern "C" {
    void sfx_start(int ch, const void* data, int len, int vol, int sep) {
        auto p = static_cast<const uint8_t*>(data);
        if (ch < 0 || ch >= 32 || len < 40 || p[0] != 3) return;
        int rate = p[2] | (p[3] << 8);
        int count = p[4] | (p[5] << 8) | (p[6] << 16) | (p[7] << 24);
        if (count <= 32 || count > len - 8) return;
        std::lock_guard guard(s_lock);
        auto& fx = s_sfx[ch];
        fx.data.assign(p + 24, p + 8 + count - 16);
        fx.pos = 0;
        fx.step = static_cast<double>(rate) / RATE;
        setPan(fx, vol, sep);
        fx.on = true;
    }
    void sfx_params(int ch, int vol, int sep) {
        std::lock_guard guard(s_lock);
        if (ch >= 0 && ch < 32) setPan(s_sfx[ch], vol, sep);
    }
    void sfx_stop(int ch) {
        std::lock_guard guard(s_lock);
        if (ch >= 0 && ch < 32) s_sfx[ch].on = false;
    }
    int sfx_playing(int ch) {
        std::lock_guard guard(s_lock);
        return ch >= 0 && ch < 32 && s_sfx[ch].on;
    }
    void mus_load(const void* data, int len) {
        std::lock_guard guard(s_lock);
        s_playing = false;
        auto p = static_cast<const uint8_t*>(data);
        if (len < 8 || std::memcmp(p, "MUS\x1a", 4) != 0) { s_song.clear(); return; }
        s_song.assign(p, p + len);
        s_start = p[6] | (p[7] << 8);
    }
    void mus_play(int loop) {
        std::lock_guard guard(s_lock);
        s_loop = loop;
        rewindSong();
        s_playing = !s_song.empty();
    }
    void mus_stop(void) { std::lock_guard guard(s_lock); s_playing = false; }
    void mus_pause(int p) { std::lock_guard guard(s_lock); s_paused = p; }
    void mus_volume(int v) { std::lock_guard guard(s_lock); s_volume = v; }
}

void musicSetActive(bool active) {
    auto engine = FMODAudioEngine::sharedEngine();
    if (engine->m_backgroundMusicChannel) engine->m_backgroundMusicChannel->setPaused(active);
    if (active && !s_sound) {
        FMOD_CREATESOUNDEXINFO info = {};
        info.cbsize = sizeof(info);
        info.numchannels = 2;
        info.defaultfrequency = RATE;
        info.format = FMOD_SOUND_FORMAT_PCM16;
        info.decodebuffersize = 2048;
        info.length = RATE * 4;
        info.pcmreadcallback = fill;
        if (engine->m_system->createStream(nullptr, FMOD_OPENUSER | FMOD_LOOP_NORMAL, &info, &s_sound) != FMOD_OK) return;
        engine->m_system->playSound(s_sound, nullptr, false, &s_channel);
    }
    if (s_channel) s_channel->setPaused(!active);
}
