#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <chrono>
#include <csetjmp>
#include <deque>
#include <set>
#include <cstdio>
#include <cmath>
#include "music.hpp"

extern "C" {
#include <doomgeneric.h>
#include <doomkeys.h>
    void gddoom_turn(int dx);
    int gddoom_in_menu(void);
    void gddoom_set_save_dir(const char* dir);
    int gddoom_save(void);
    int gddoom_load(void);
    int gddoom_weapon_key(int dir);
}

using namespace geode::prelude;

// ---------- платформа doomgeneric ----------
static std::deque<std::pair<int, unsigned char>> s_keys;
static std::jmp_buf s_exitJump;
static bool s_started = false, s_dead = false;

static void pushKey(bool down, unsigned char key) { s_keys.push_back({down, key}); }

extern "C" {
    void gddoom_exit(int code) {
        log::error("Doom exit({})", code);
        s_dead = true;
        std::longjmp(s_exitJump, 1);
    }
    void DG_Init() {}
    void DG_DrawFrame() {}
    void DG_SetWindowTitle(const char*) {}
    void DG_SleepMs(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
    uint32_t DG_GetTicksMs() {
        using namespace std::chrono;
        static auto start = steady_clock::now();
        return (uint32_t)duration_cast<milliseconds>(steady_clock::now() - start).count();
    }
    int DG_GetKey(int* pressed, unsigned char* key) {
        if (s_keys.empty()) return 0;
        *pressed = s_keys.front().first;
        *key = s_keys.front().second;
        s_keys.pop_front();
        return 1;
    }
}

// ---------- экран ----------
struct PadButton { const char* text; unsigned char key; CCRect rect; int touches = 0; };

class DoomLayer : public CCLayerColor {
    CCTexture2D* m_tex = nullptr;
    std::vector<uint32_t> m_pixels;
    std::vector<PadButton> m_buttons;
    std::map<int, int> m_touches; // id касания -> кнопка
    CCDrawNode* m_stick = nullptr;
    int m_stickId = -1;
    CCPoint m_stickBase;
    std::set<unsigned char> m_stickKeys;
    float m_turn = 0;
    int m_weaponKey = 0, m_weaponHold = 0;

    bool init() override {
        if (!CCLayerColor::initWithColor({0, 0, 0, 255})) return false;
        auto win = CCDirector::get()->getWinSize();
        m_pixels.assign(DOOMGENERIC_RESX * DOOMGENERIC_RESY, 0xFF000000);

        m_tex = new CCTexture2D();
        m_tex->initWithData(m_pixels.data(), kCCTexture2DPixelFormat_RGBA8888,
            DOOMGENERIC_RESX, DOOMGENERIC_RESY, {(float)DOOMGENERIC_RESX, (float)DOOMGENERIC_RESY});
        auto screen = CCSprite::createWithTexture(m_tex);
        m_tex->release();
        // 4:3, как в оригинале
        float h = win.height, w = h * 4.f / 3.f;
        screen->setScaleX(w / screen->getContentWidth());
        screen->setScaleY(h / screen->getContentHeight());
        screen->setPosition(win / 2);
        this->addChild(screen);

        float W = win.width, H = win.height;
        auto add = [&](const char* t, unsigned char k, float x, float y) {
            m_buttons.push_back({t, k, {x - 23, y - 23, 46, 46}});
            auto bg = CCLayerColor::create({255, 255, 255, 45}, 46, 46);
            bg->setPosition({x - 23, y - 23});
            this->addChild(bg);
            auto label = CCLabelBMFont::create(t, "bigFont.fnt");
            label->limitLabelWidth(40.f, .5f, .1f);
            label->setPosition({x, y});
            this->addChild(label);
        };
        add("FIRE", KEY_FIRE, W - 45, 80);
        add("USE", KEY_USE, W - 100, 40);
        auto arrow = [&](unsigned char code, float x, bool flip) {
            m_buttons.push_back({"", code, {x - 25, 115, 50, 50}});
            auto spr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            spr->setScale(.75f);
            spr->setFlipX(flip);
            spr->setOpacity(200);
            spr->setPosition({x, 140});
            this->addChild(spr);
        };
        arrow(2, W - 100, false); // прошлое оружие
        arrow(3, W - 40, true);   // следующее
        add("OK", KEY_ENTER, W - 100, H - 30);
        add("MENU", KEY_ESCAPE, W - 45, H - 30);
        add("Y", 'y', W - 45, H - 85);
        add("X", 1, 30, H - 30); // закрыть
        add("SAVE", 4, 85, H - 30);
        add("LOAD", 5, 140, H - 30);

        m_stick = CCDrawNode::create();
        m_stick->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        this->addChild(m_stick, 5);
        drawStick({90, 90}, {90, 90});
        musicSetActive(true);

        this->setKeypadEnabled(true);
        this->setKeyboardEnabled(true);
        CCTouchDispatcher::get()->addTargetedDelegate(this, -500, true);
        this->scheduleUpdate();
        return true;
    }

    void onExit() override {
        CCTouchDispatcher::get()->removeDelegate(this);
        for (auto [id, i] : m_touches) release(i);
        m_touches.clear();
        endStick();
        if (m_weaponHold) pushKey(false, m_weaponKey);
        m_weaponHold = 0;
        musicSetActive(false);
        CCLayerColor::onExit();
    }

    void update(float) override {
        if (s_dead) return;
        static uint32_t last = 0;
        uint32_t now = DG_GetTicksMs();
        if (now - last < 28) return; // ~35 тиков в секунду
        last = now;
        if (m_weaponHold && --m_weaponHold == 0) pushKey(false, m_weaponKey);
        if (int dx = (int)m_turn) { gddoom_turn(dx); m_turn -= dx; }
        if (setjmp(s_exitJump) == 0) doomgeneric_Tick();
        else return;

        // Doom отдаёт XRGB (в памяти BGRX), OpenGL ждёт RGBA
        for (size_t i = 0; i < m_pixels.size(); i++) {
            uint32_t p = DG_ScreenBuffer[i];
            m_pixels[i] = 0xFF000000 | (p & 0x00FF00) | ((p >> 16) & 0xFF) | ((p & 0xFF) << 16);
        }
        ccGLBindTexture2D(m_tex->getName());
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, DOOMGENERIC_RESX, DOOMGENERIC_RESY,
            GL_RGBA, GL_UNSIGNED_BYTE, m_pixels.data());
    }

    // ----- касания -----
    int hit(CCPoint p) {
        for (int i = 0; i < (int)m_buttons.size(); i++)
            if (m_buttons[i].rect.containsPoint(p)) return i;
        return -1;
    }
    void press(int i) {
        if (i < 0) return;
        auto& b = m_buttons[i];
        if (b.touches++ || b.key == 1) return;
        if (b.key == 2 || b.key == 3) { // смена оружия
            if (m_weaponHold) return;
            m_weaponKey = gddoom_weapon_key(b.key == 2 ? -1 : 1);
            if (!m_weaponKey) return;
            pushKey(true, m_weaponKey);
            m_weaponHold = 3; // держим несколько тиков, иначе Doom не заметит
        } else if (b.key == 4) {
            if (!gddoom_save()) Notification::create("Сохранить можно только во время игры")->show();
        } else if (b.key == 5) {
            if (!gddoom_load()) Notification::create("Сохранения пока нет")->show();
            else if (gddoom_in_menu()) { pushKey(true, KEY_ESCAPE); pushKey(false, KEY_ESCAPE); }
        } else pushKey(true, b.key);
    }
    void release(int i) {
        if (i < 0) return;
        auto& b = m_buttons[i];
        if (--b.touches == 0 && b.key > 5) pushKey(false, b.key);
    }
    // ----- стик -----
    void circle(CCPoint c, float r, ccColor4F fill, ccColor4F border) {
        CCPoint v[40];
        for (int i = 0; i < 40; i++) {
            float a = i * 6.2831853f / 40;
            v[i] = {c.x + r * std::cos(a), c.y + r * std::sin(a)};
        }
        m_stick->drawPolygon(v, 40, fill, 1.5f, border);
    }
    void drawStick(CCPoint base, CCPoint knob) {
        m_stick->clear();
        circle(base, 50, {0, 0, 0, .35f}, {1, 1, 1, .6f});
        circle(knob, 22, {.3f, .85f, .2f, .85f}, {1, 1, 1, .9f});
    }
    void setStickKeys(std::set<unsigned char> keys) {
        for (auto k : m_stickKeys) if (!keys.count(k)) pushKey(false, k);
        for (auto k : keys) if (!m_stickKeys.count(k)) pushKey(true, k);
        m_stickKeys = std::move(keys);
    }
    void moveStick(CCPoint p) {
        float dx = p.x - m_stickBase.x, dy = p.y - m_stickBase.y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len > 50) { dx *= 50 / len; dy *= 50 / len; }
        drawStick(m_stickBase, {m_stickBase.x + dx, m_stickBase.y + dy});
        bool menu = gddoom_in_menu();
        std::set<unsigned char> keys;
        if (dy > 18) keys.insert(KEY_UPARROW);
        if (dy < -18) keys.insert(KEY_DOWNARROW);
        if (dx > 18) keys.insert(menu ? KEY_RIGHTARROW : KEY_STRAFE_R);
        if (dx < -18) keys.insert(menu ? KEY_LEFTARROW : KEY_STRAFE_L);
        if (!menu && len > 46) keys.insert(KEY_RSHIFT); // бег
        setStickKeys(std::move(keys));
    }
    void endStick() {
        if (m_stickId < 0) return;
        m_stickId = -1;
        setStickKeys({});
        drawStick({90, 90}, {90, 90});
    }

    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        auto p = t->getLocation();
        int i = hit(p);
        if (i < 0 && m_stickId < 0 && p.x < CCDirector::get()->getWinSize().width * .4f) {
            m_stickId = t->getID();
            m_stickBase = p;
            moveStick(p);
        } else {
            m_touches[t->getID()] = i;
            press(i);
        }
        return true; // не пропускать касания в меню GD
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (t->getID() == m_stickId) return moveStick(t->getLocation());
        // свайп поворачивает, даже если палец начал на FIRE
        m_turn += (t->getLocation().x - t->getPreviousLocation().x) * 14.f;
    }
    void ccTouchEnded(CCTouch* t, CCEvent*) override {
        if (t->getID() == m_stickId) return endStick();
        int i = m_touches[t->getID()];
        m_touches.erase(t->getID());
        release(i);
        if (i >= 0 && m_buttons[i].key == 1) this->removeFromParent();
    }
    void ccTouchCancelled(CCTouch* t, CCEvent*) override {
        if (t->getID() == m_stickId) return endStick();
        release(m_touches[t->getID()]);
        m_touches.erase(t->getID());
    }

    // ----- клавиатура (ПК) -----
    static unsigned char mapKey(enumKeyCodes k) {
        switch (k) {
            case KEY_W: case KEY_Up: return KEY_UPARROW;
            case KEY_S: case KEY_Down: return KEY_DOWNARROW;
            case KEY_Left: return KEY_LEFTARROW;
            case KEY_Right: return KEY_RIGHTARROW;
            case KEY_A: return KEY_STRAFE_L;
            case KEY_D: return KEY_STRAFE_R;
            case KEY_Control: return KEY_FIRE;
            case KEY_Space: case KEY_E: return KEY_USE;
            case KEY_Enter: return KEY_ENTER;
            case KEY_Y: return 'y';
            case KEY_N: return 'n';
            default: break;
        }
        if (k >= KEY_One && k <= KEY_Seven) return '1' + (k - KEY_One);
        return 0;
    }
    void keyDown(enumKeyCodes k, double) override {
        if (k == KEY_Escape) return pushKey(true, KEY_ESCAPE), pushKey(false, KEY_ESCAPE);
        if (auto d = mapKey(k)) pushKey(true, d);
    }
    void keyUp(enumKeyCodes k, double) override {
        if (auto d = mapKey(k)) pushKey(false, d);
    }
    void keyBackClicked() override { // Back на Android = меню Doom
        #ifdef GEODE_IS_ANDROID
        pushKey(true, KEY_ESCAPE);
        pushKey(false, KEY_ESCAPE);
        #endif
    }

public:
    static void open() {
        if (s_dead) {
            FLAlertLayer::create("Doom", "Doom остановлен. Перезапустите игру.", "OK")->show();
            return;
        }
        if (!s_started) {
            auto found = CCFileUtils::get()->fullPathForFilename("dev.gddoom/doom1.wad", false);
            static std::string path = found.c_str();
            if (auto f = std::fopen(path.c_str(), "rb")) std::fclose(f);
            else {
                FLAlertLayer::create("Doom", "Нет doom1.wad в ресурсах мода", "OK")->show();
                return;
            }
            static char a0[] = "doom", a1[] = "-iwad";
            static char* argv[] = {a0, a1, path.data(), nullptr};
            if (setjmp(s_exitJump) != 0) return;
            doomgeneric_Create(3, argv);
            s_started = true;
            auto writable = CCFileUtils::get()->getWritablePath();
            std::string saveDir = writable.c_str();
            if (!saveDir.empty() && saveDir.back() != '/' && saveDir.back() != '\\') saveDir += '/';
            gddoom_set_save_dir(saveDir.c_str());
        }
        s_keys.clear();
        auto layer = new DoomLayer();
        if (layer->init()) {
            layer->autorelease();
            CCScene::get()->addChild(layer, 1000);
        } else delete layer;
    }
};

class $modify(DoomMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (auto menu = this->getChildByID("bottom-menu")) {
            auto btn = CCMenuItemExt::createSpriteExtra(
                ButtonSprite::create("DOOM"), [](auto) { DoomLayer::open(); });
            btn->setID("doom-button"_spr);
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    }
};
