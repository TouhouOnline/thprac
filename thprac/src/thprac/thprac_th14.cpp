#include "thprac_games.h"
#ifdef THPRAC_PORTABLE
#include "thprac_version.h"
#include <cstdio>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include "GameSession.hpp"
#include "EnemyCommands.hpp"
#include "EnemyFrame.hpp"
#include "StageCompletion.hpp"
#include "ItemRewards.hpp"
#include "RuntimePaths.hpp"
#include "MusicCatalog.hpp"
#include "AudioDevice.hpp"
#include "hooks.hpp"
#include "Renderer.hpp"
#include "portable/sdl.hpp"
#include "thprac_games_hooks.h"
#include <filesystem>
#include <bit>
#include <fstream>
#endif
#include "thprac_utils.h"
#include <list>
#include <format>
#ifndef THPRAC_PORTABLE
#include <d3d9.h>
#endif


namespace THPrac {
#ifdef THPRAC_PORTABLE
#ifdef _WIN32
std::wstring LauncherGetDataDir()
{
    return std::filesystem::u8path(th11::runtime::save_path()).wstring() + L"\\";
}
#else
std::string LauncherGetDataDir() { return th11::runtime::save_path() + "/"; }
#ifndef __EMSCRIPTEN__
namespace Gui {
const char* LocaleFontFallback() { return th11::desktop::paths.font.c_str(); }
}
#endif
#endif
#endif
namespace TH14 {
#ifdef THPRAC_PORTABLE
    static th11::GameSession* game;
    static uint32_t pressedKeys, repeatedKeys;
    static bool Playing() { return game && game->battle && game->battle->player; }
    static int ItemCount()
    {
        if (!Playing()) return 0;
        const auto& items = game->battle->items;
        int count = 0;
        if (items.storage) {
            for (unsigned i = 0; i < items.capacity; ++i) {
                const auto& item = items.at(i);
                if (item.state && item.type >= 1 && item.type <= 3) ++count;
            }
        }
        return count;
    }
#endif
    bool g_show_bullet_hitbox = false;
    enum addrs {
        BOMB_PTR = 0x4DB52C,
        ENEMY_MANAGER_PTR = 0x4db544,
        CHARA_ADDR = 0x4f5828,
        SUBSHOT_ADDR = 0x4f582c,
        PLAYER_PTR = 0x4db67c,
        STAGE_NUM = 0x4f58a4,
        WINDOW_PTR = 0x4f5a18,
    };
    int g_lock_timer = 0;
    bool g_lock_timer_flag = false;
    
    using std::pair;
    struct THPracParam {
        int32_t mode;
        int32_t stage;
        int32_t section;
        int32_t phase;

        int64_t score;
        int32_t life;
        int32_t life_fragment;
        int32_t bomb;
        int32_t bomb_fragment;
        int32_t cycle;
        int32_t power;
        int32_t value;
        int32_t graze;

        int32_t faketype;
        float st6bs8_phase;

        bool dlg;
        bool keepSpellDrops;

        bool _playLock = false;
        void Reset()
        {
            memset(this, 0, sizeof(THPracParam));
        }
        bool ReadJson(std::string& json)
        {
            ParseJson();

            ForceJsonValue(game, "th14");
            GetJsonValue(mode);
            GetJsonValue(stage);
            GetJsonValue(section);
            GetJsonValue(phase);
            GetJsonValueEx(dlg, Bool);
            GetJsonValueEx(keepSpellDrops, Bool);

            GetJsonValue(score);
            GetJsonValue(life);
            GetJsonValue(life_fragment);
            GetJsonValue(bomb);
            GetJsonValue(bomb_fragment);
            GetJsonValue(cycle);
            GetJsonValue(power);
            GetJsonValue(value);
            GetJsonValue(graze);
            GetJsonValue(faketype);
            GetJsonValue(st6bs8_phase);

#ifdef THPRAC_PORTABLE
            if (mode == 1 && (life < 0 || life > 8 || life_fragment < 0 || life_fragment > 2 ||
                bomb < 0 || bomb > 8 || bomb_fragment < 0 || bomb_fragment > 7 || cycle < 0 || cycle > 4 ||
                power < 0 || power > 400 || graze < 0 || graze > 999999 || value < 0 || value > 500000 ||
                score < 0 || score > 9999999990LL || phase < 0 || phase > 64 || !std::isfinite(st6bs8_phase))) return false;
            if (faketype < 0 || faketype > 2 || (mode == 2 && (phase < 0 || phase > 4))) return false;
#endif
            return true;
        }
        std::string GetJson()
        {
            if (mode == 1) {
                CreateJson();

                AddJsonValueEx(version, GetVersionStr(), jalloc);
                AddJsonValueEx(game, "th14", jalloc);
                AddJsonValue(mode);
                AddJsonValue(stage);
                if (section)
                    AddJsonValue(section);
                if (phase)
                    AddJsonValue(phase);
                if (dlg)
                    AddJsonValue(dlg) 
                if (keepSpellDrops)
                    AddJsonValue(keepSpellDrops)

                AddJsonValue(score);
                AddJsonValue(life);
                AddJsonValue(life_fragment);
                AddJsonValue(bomb);
                AddJsonValue(bomb_fragment);
                AddJsonValue(cycle);
                AddJsonValue(power);
                AddJsonValue(value);
                AddJsonValue(graze);
                AddJsonValue(faketype);
                AddJsonValue(st6bs8_phase);

                ReturnJson();
            } else if (mode == 2) {
                CreateJson();

                AddJsonValueEx(version, GetVersionStr(), jalloc);
                AddJsonValueEx(game, "th14", jalloc);
                AddJsonValue(mode);
                AddJsonValue(phase);

                ReturnJson();
            }

            CreateJson();
            (void)jalloc;
            ReturnJson();
        }
    };
    THPracParam thPracParam {};

    class THGuiPrac : public Gui::GameGuiWnd {
        THGuiPrac() noexcept
        {
            *mMode = 1;
            *mLife = 8;
            *mBomb = 8;
            *mPower = 400;
            *mValue = 10000;

            SetFade(0.8f, 0.1f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            OnLocaleChange();
        }
        SINGLETON(THGuiPrac)
    public:

#ifdef THPRAC_PORTABLE
        THPRAC_NOINLINE void State(int state, int difficulty, int shot)
#else
        THPRAC_NOINLINE void State(int state)
#endif
        {
            switch (state) {
            case 0:
                break;
            case 1:
#ifdef THPRAC_PORTABLE
                mDiffculty = difficulty;
                mShotType = shot;
#else
                mDiffculty = *((int32_t*)0x4f5834);
                mShotType = *((int32_t*)0x4f582c);
#endif
                SetFade(0.8f, 0.1f);
                Open();
                thPracParam.Reset();
            case 2:
                break;
            case 3:
                SetFade(0.8f, 0.1f);
                Close();

                // Fill Param
                thPracParam.mode = *mMode;
                thPracParam.stage = *mStage;
                thPracParam.section = CalcSection();
                thPracParam.phase = SpellPhase() ? *mPhase : 0;
                if (SectionHasDlg(thPracParam.section))
                    thPracParam.dlg = *mDlg;
                if (SectionHasSpellDrops(thPracParam.section))
                    thPracParam.keepSpellDrops = *mKeepSpellDrops;

                thPracParam.score = *mScore;
                thPracParam.life = *mLife;
                thPracParam.life_fragment = *mLifeFragment;
                thPracParam.bomb = *mBomb;
                thPracParam.bomb_fragment = *mBombFragment;
                thPracParam.cycle = *mCycle;
                thPracParam.power = *mPower;
                thPracParam.value = *mValue;
                thPracParam.graze = *mGraze;
                thPracParam.faketype = *mFakeType;
                thPracParam.st6bs8_phase = *mST6BS8_Custom;
                break;
            case 4:
                Close();
                *mNavFocus = 0;
                break;
            default:
                break;
            }
        }

    protected:
        virtual void OnLocaleChange() override
        {
            SetTitle(S(TH_MENU));
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                SetSizeRel(0.5f, 0.81f);
                SetPosRel(0.4f, 0.14f);
                SetItemWidthRel(-0.100f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_EN_US:
                SetSizeRel(0.6f, 0.75f);
                SetPosRel(0.35f, 0.165f);
                SetItemWidthRel(-0.100f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_JA_JP:
                SetSizeRel(0.56f, 0.81f);
                SetPosRel(0.37f, 0.14f);
                SetItemWidthRel(-0.105f);
                SetAutoSpacing(true);
                break;
            default:
                break;
            }
        }
        virtual void OnContentUpdate() override
        {
            ImGui::TextUnformatted(S(TH_MENU));
            ImGui::Separator();

            PracticeMenu();
        }
        const th_glossary_t* SpellPhase()
        {
            auto section = CalcSection();
            if (section == TH14_ST6_BOSS9) {
                return TH_SPELL_PHASE1;
            } else if (section == TH14_ST6_BOSS10) {
                return TH14_SPELL_4PHASE;
            } else if (section == TH14_ST7_END_S9) {
                return TH14_SPELL_PHASE_TIMEOUT;
            } else if (section == TH14_ST7_END_S10){
                return TH14_SPELL_5PHASE;
            } else if (section == TH14_ST3_MID2_HL){
                return TH_TIMEOUT_SETTING;
            } else if (section == TH14_ST6_BOSS8) {
                return TH_MODE_SELECT;
            }
            return nullptr;
        }
        void PracticeMenu()
        {
            mMode();
            if (mStage())
                *mSection = *mChapter = 0;
            if (*mMode == 1) {
                if (mWarp())
                    *mSection = *mChapter = *mPhase = 0;
                if (*mWarp)
                    SectionWidget();
                
                mLife();
                mLifeFragment();
                mBomb();
                mBombFragment();
                mCycle();
                auto power_str = std::to_string((float)(*mPower) / 100.0f).substr(0, 4);
                mPower(power_str.c_str());
                mValue();
                mValue.RoundDown(10);
                mGraze();
                mScore();
                mScore.RoundDown(10);
            }

            mNavFocus();
        }
        int CalcSection()
        {
            int chapterId = 0;
            switch (*mWarp) {
            case 1: // Chapter
                // Chapter Id = 10000 + Stage * 100 + Section
                chapterId += (*mStage + 1) * 100;
                chapterId += *mChapter;
                chapterId += 10000; // Base of chapter ID is 1000.
                return chapterId;
                break;
            case 2:
            case 3: // Mid boss & End boss
                return th_sections_cba[*mStage][*mWarp - 2][*mSection];
                break;
            case 4:
            case 5: // Non-spell & Spellcard
                return th_sections_cbt[*mStage][*mWarp - 4][*mSection];
                break;
            default:
                return 0;
                break;
            }
        }
        bool SectionHasDlg(int32_t section)
        {
            switch (section) {
            case TH14_ST1_BOSS1:
            case TH14_ST2_BOSS1:
            case TH14_ST3_BOSS1:
            case TH14_ST4_BOSS1:
            case TH14_ST5_BOSS1:
            case TH14_ST6_BOSS1:
            case TH14_ST7_END_NS1:
            case TH14_ST7_MID1:
                return true;
            default:
                return false;
            }
        }
        bool SectionHasSpellDrops(int32_t section)
        {
            switch (section) {
            case TH14_ST1_BOSS3:
            case TH14_ST2_BOSS3:
            case TH14_ST3_MID2_EN:
            case TH14_ST3_BOSS3:
            case TH14_ST3_BOSS5:
            case TH14_ST4_MID2:
            case TH14_ST4_BOSS3:
            case TH14_ST4_BOSS5:
            case TH14_ST5_BOSS3:
            case TH14_ST5_BOSS5:
            case TH14_ST5_BOSS7:
            case TH14_ST6_MID2:
            case TH14_ST6_BOSS3:
            case TH14_ST6_BOSS5:
            case TH14_ST6_BOSS7:
            case TH14_ST6_BOSS9:
            case TH14_ST6_BOSS10:
            case TH14_ST7_MID3:
            case TH14_ST7_END_NS2:
            case TH14_ST7_END_NS3:
            case TH14_ST7_END_NS4:
            case TH14_ST7_END_NS5:
            case TH14_ST7_END_NS6:
            case TH14_ST7_END_NS7:
            case TH14_ST7_END_NS8:
            case TH14_ST7_END_S9:
                return true;
            default:
                return false;
            }
        }
        void SectionWidget()
        {
            int st_offset = 0;
            if (*mStage == 3)
            {
                mFakeType();
                if (*mFakeType == 0)
                    st_offset = 4 + mShotType;
                else
                    st_offset = 4 + (*mFakeType == 1 ? 0 : 1);
            }
            static char chapterStr[256] {};
            auto& chapterCounts = mChapterSetup[*mStage];

            switch (*mWarp) {
            case 1: // Chapter
                mChapter.SetBound(1, chapterCounts[0] + chapterCounts[1]);

                if (chapterCounts[1] == 0 && chapterCounts[0] != 0) {
                    std::snprintf(chapterStr, sizeof(chapterStr), S(TH_STAGE_PORTION_N), *mChapter);
                } else if (*mChapter <= chapterCounts[0]) {
                    std::snprintf(chapterStr, sizeof(chapterStr), S(TH_STAGE_PORTION_1), *mChapter);
                } else {
                    std::snprintf(chapterStr, sizeof(chapterStr), S(TH_STAGE_PORTION_2), *mChapter - chapterCounts[0]);
                };

                mChapter(chapterStr);
                break;
            case 2:
            case 3: { // Mid boss & End boss
                const th_sections_t* sections = th_sections_cba[*mStage][*mWarp - 2];
                if (mSection(TH_WARP_SELECT[*mWarp],
                        th_sections_cba[*mStage + st_offset][*mWarp - 2],
                        th_sections_str[::THPrac::Gui::LocaleGet()][mDiffculty]))
                    *mPhase = 0;
                if (SectionHasDlg(sections[*mSection]))
                    mDlg();
                mPhase(TH_PHASE, SpellPhase());

                if (SectionHasSpellDrops(sections[*mSection]))
                    mKeepSpellDrops();
                break;
            }
            case 4:
            case 5: { // Non-spell & Spellcard
                const th_sections_t* sections = th_sections_cbt[*mStage][*mWarp - 4];
                if (mSection(TH_WARP_SELECT[*mWarp],
                        th_sections_cbt[*mStage + st_offset][*mWarp - 4],
                        th_sections_str[::THPrac::Gui::LocaleGet()][mDiffculty]))
                    *mPhase = 0;
                if (SectionHasDlg(sections[*mSection]))
                    mDlg();
                mPhase(TH_PHASE, SpellPhase());

                if (sections[*mSection] == TH14_ST6_BOSS8 && *mPhase) {
                    mST6BS8_Custom();
                }
                if (SectionHasSpellDrops(sections[*mSection]))
                    mKeepSpellDrops();
                break;
            }
            default:
                break;
            }
        }

        Gui::GuiCombo mMode { TH_MODE, TH_MODE_SELECT };
        Gui::GuiCombo mStage { TH_STAGE, TH_STAGE_SELECT };
        Gui::GuiCombo mWarp { TH_WARP, TH_WARP_SELECT };
        Gui::GuiCombo mSection { TH_MODE };
        Gui::GuiCombo mPhase { TH_PHASE };
        Gui::GuiCheckBox mDlg { TH_DLG };
        Gui::GuiCheckBox mKeepSpellDrops { TH_DROP_ITEMS };
        Gui::GuiCombo mCycle { TH_CYCLE, TH14_CYCLE_LIST };
        Gui::GuiCombo mFakeType { TH14_FAKE_TYPE, TH14_FAKE_TYPE_LIST };

        Gui::GuiSlider<int, ImGuiDataType_S32> mChapter { TH_CHAPTER, 0, 0 };
        Gui::GuiDrag<int64_t, ImGuiDataType_S64> mScore { TH_SCORE, 0, 9999999990, 10, 100000000 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mLife { TH_LIFE, 0, 8 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mLifeFragment { TH_LIFE_FRAGMENT, 0, 2 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mBomb { TH_BOMB, 0, 8 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mBombFragment { TH_BOMB_FRAGMENT, 0, 7 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mPower { TH_POWER, 100, 400 };

        Gui::GuiSlider<float, ImGuiDataType_Float> mST6BS8_Custom { TH_BT_PHASE, -1.0f, 1.0f};

        Gui::GuiDrag<int, ImGuiDataType_S32> mValue { TH_VALUE, 0, 999990, 10, 100000 };
        Gui::GuiDrag<int, ImGuiDataType_S32> mGraze { TH_GRAZE, 0, 999999, 1, 100000 };

        Gui::GuiNavFocus mNavFocus { TH_STAGE, TH_MODE, TH_WARP, TH_DLG,
            TH_MID_STAGE, TH_END_STAGE, TH_NONSPELL, TH_SPELL, TH_PHASE, TH_CHAPTER,
            TH_SCORE, TH_LIFE, TH_LIFE_FRAGMENT, TH_BOMB, TH_BOMB_FRAGMENT, TH_CYCLE,
            TH_POWER, TH_VALUE, TH_GRAZE, TH14_FAKE_TYPE };

        friend class THGuiRep;
        static constexpr int mChapterSetup[7][2] {
            { 3, 2 },
            { 3, 3 },
            { 3, 3 },
            { 4, 3 },
            { 4, 2 },
            { 4, 0 },
            { 4, 5 },
        };

        int mDiffculty = 0;
        int mShotType = 0;
    };
    class THGuiRep : public Gui::GameGuiWnd {
#ifdef THPRAC_PORTABLE
        THGuiRep() noexcept = default;
#else
        THGuiRep() noexcept
        {
            wchar_t appdata[MAX_PATH];
            GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
            mAppdataPath = appdata;
        }
        std::wstring mAppdataPath;
#endif
        SINGLETON(THGuiRep)
    public:

#ifdef THPRAC_PORTABLE
        void CheckReplay(std::span<const uint8_t> bytes)
        {
            mParamStatus = ReplayLoadParam(bytes, mRepParam, "t13r",
                THGuiPrac::mChapterSetup, th_sections_cba, th_sections_cbt, 3, true);
            if (!mParamStatus) mRepParam.Reset();
        }
#else
        void CheckReplay()
        {
            uint32_t index = GetMemContent(0x4db6a4, 0x5aec);
            char* repName = (char*)GetMemAddr(0x4db6a4, index * 4 + 0x5af4, 0x220);
            std::wstring repDir(mAppdataPath);
            repDir.append(L"\\ShanghaiAlice\\th14\\replay\\");
            repDir.append(mb_to_utf16(repName, 932));

            std::string param;
            if (ReplayLoadParam(repDir.c_str(), param) && mRepParam.ReadJson(param))
                mParamStatus = true;
            else
                mRepParam.Reset();
        }
#endif

        bool mRepStatus = false;
#ifdef THPRAC_PORTABLE
        void State(int state, std::span<const uint8_t> bytes = {})
#else
        void State(int state)
#endif
        {
            switch (state) {
            case 1:
                mRepStatus = false;
                mParamStatus = false;
                thPracParam.Reset();
                break;
            case 2:
#ifdef THPRAC_PORTABLE
                CheckReplay(bytes);
#else
                CheckReplay();
#endif
                break;
            case 3:
                mRepStatus = true;
                if (mParamStatus)
                    thPracParam = mRepParam;
                break;
            default:
                break;
            }
        }

    protected:
        bool mParamStatus = false;
        THPracParam mRepParam;
    };
    class THOverlay : public Gui::GameGuiWnd {
        THOverlay() noexcept
        {
            SetTitle("Mod Menu");
            SetFade(0.5f, 0.5f);
            SetPos(10.0f, 10.0f);
            SetSize(0.0f, 0.0f);
            SetWndFlag(
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | 0);
            OnLocaleChange();
        }
        SINGLETON(THOverlay)
    public:

    protected:
        virtual void OnLocaleChange() override
        {
            float x_offset_1 = 0.0f;
            float x_offset_2 = 0.0f;
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                x_offset_1 = 0.1f;
                x_offset_2 = 0.14f;
                break;
            case Gui::LOCALE_EN_US:
                x_offset_1 = 0.1f;
                x_offset_2 = 0.14f;
                break;
            case Gui::LOCALE_JA_JP:
                x_offset_1 = 0.1f;
                x_offset_2 = 0.14f;
                break;
            default:
                break;
            }

            mMenu.SetTextOffsetRel(x_offset_1, x_offset_2);
            mMuteki.SetTextOffsetRel(x_offset_1, x_offset_2);
            mInfLives.SetTextOffsetRel(x_offset_1, x_offset_2);
            mInfBombs.SetTextOffsetRel(x_offset_1, x_offset_2);
            mInfPower.SetTextOffsetRel(x_offset_1, x_offset_2);
            mTimeLock.SetTextOffsetRel(x_offset_1, x_offset_2);
            mAutoBomb.SetTextOffsetRel(x_offset_1, x_offset_2);
            mElBgm.SetTextOffsetRel(x_offset_1, x_offset_2);
            mInGameInfo.SetTextOffsetRel(x_offset_1, x_offset_2);
            mEnemyMuteki.SetTextOffsetRel(x_offset_1, x_offset_2);
        }
        virtual void OnContentUpdate() override
        {
            mMuteki();
            mInfLives();
            mInfBombs();
            mInfPower();
            mTimeLock();
            mAutoBomb();
            mElBgm();
            mInGameInfo();
            mEnemyMuteki();
        }
        virtual void OnPreUpdate() override
        {
            if (mMenu(false) && !ImGui::IsAnyItemActive()) {
                if (*mMenu) {
                    Open();
                } else {
                    Close();
                }
            }
        }

        Gui::GuiHotKeyChord mMenu { "ModMenuToggle", "BACKSPACE", Gui::GetBackspaceMenuChord() };

#ifdef THPRAC_PORTABLE
        Gui::GuiHotKey mMuteki { TH_MUTEKI, "F1", VK_F1 };

        Gui::GuiHotKey mInfBombs { TH_INFBOMBS, "F3", VK_F3 };

        Gui::GuiHotKey mInfPower { TH_INFPOWER, "F4", VK_F4 };


        Gui::GuiHotKey mAutoBomb { TH_AUTOBOMB, "F6", VK_F6 };
    public:
        Gui::GuiHotKey mInfLives { TH_INFLIVES2, "F2", VK_F2,};

        Gui::GuiHotKey mTimeLock { TH_TIMELOCK, "F5", VK_F5 };

        Gui::GuiHotKey mElBgm { TH_EL_BGM, "F7", VK_F7 };
        Gui::GuiHotKey mInGameInfo {  THPRAC_INGAMEINFO, "F8",  VK_F8, };


        Gui::GuiHotKey mEnemyMuteki { TH_ENEMY_MUTEKI, "U", 'U' };
#else
        HOTKEY_DEFINE(mMuteki, TH_MUTEKI, "F1", VK_F1)
        PATCH_HK(0x44F877, "01")
        HOTKEY_ENDDEF();

        HOTKEY_DEFINE(mInfBombs, TH_INFBOMBS, "F3", VK_F3)
        PATCH_HK(0x412173, "90")
        HOTKEY_ENDDEF();

        HOTKEY_DEFINE(mInfPower, TH_INFPOWER, "F4", VK_F4)
        PATCH_HK(0x44DDA5, "58")
        HOTKEY_ENDDEF();


        HOTKEY_DEFINE(mAutoBomb, TH_AUTOBOMB, "F6", VK_F6)
        EHOOK_HK(0x44DEC4, 7, {
            if (GetMemContent(BOMB_PTR, 0x40)) {
                pCtx->Eip = 0x44DFD1;
            } else {
                pCtx->Eip = 0x44DED1;
            }
        })
        HOTKEY_ENDDEF();
    public:
        Gui::GuiHotKey mInfLives { TH_INFLIVES2, "F2", VK_F2,};

        HOTKEY_DEFINE(mTimeLock, TH_TIMELOCK, "F5", VK_F5)
        PATCH_HK(0x41C5DD, "eb"),
        PATCH_HK(0x424ACA, "90"),
        EHOOK_HK(0x483c4f, 4, { // freeze ECL sub time for stage 5's MainLatter
            if (GetMemContent(STAGE_NUM) != 5) return;

            constexpr uint32_t st5MainLatterID = 65;
            const uint32_t eclSubArr = GetMemContent(ENEMY_MANAGER_PTR, 0xcc, 0x8c);
            const uint32_t st5MainLatterStart = GetMemContent(eclSubArr + 0x8 * st5MainLatterID + 0x4);
            const uint32_t st5MainLatterEnd = GetMemContent(eclSubArr + 0x8 * (st5MainLatterID + 1) + 0x4);
            const uint32_t curInstr = *(uint32_t*)(pCtx->Edi + 0x4);

            // note: this bounds check technique does not work for every sub due to how subs
            //       are stored (not strictly contiguous) but should work for MainLatter subs
            if (curInstr >= st5MainLatterStart && curInstr < st5MainLatterEnd) {
                const bool bossExists = (bool)GetMemContent(ENEMY_MANAGER_PTR, 0x5c);

                if (bossExists) // skip increasing sub time
                    pCtx->Eip = 0x483c53;
            }
        })
        HOTKEY_ENDDEF();

        Gui::GuiHotKey mElBgm { TH_EL_BGM, "F7", VK_F7 };
        Gui::GuiHotKey mInGameInfo {  THPRAC_INGAMEINFO, "F8",  VK_F8, };

        
        HOTKEY_DEFINE(mEnemyMuteki, TH_ENEMY_MUTEKI, "U", 'U')
        PATCH_HK(0x4214C6, "9090"),
        PATCH_HK(0x4214BD, "9090")
        HOTKEY_ENDDEF();
#endif
    };

    class TH14InGameInfo : public Gui::GameGuiWnd {
        SINGLETON(TH14InGameInfo)
        TH14InGameInfo() noexcept
        {
            SetTitle("igi");
            SetFade(0.9f, 0.9f);
            SetPosRel(890.0f / 1280.0f, 560.0f / 960.0f);
            SetSizeRel(360.0f / 1280.0f, 0.0f);
            SetWndFlag(ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | 
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | 0);
            OnLocaleChange();
        }
    public:
        int32_t mMissCount;
        int32_t mBombCount;
        int32_t m05Count;
        int32_t m08Count;
        int32_t m12Count;
        int32_t m16Count;
        int32_t m20Count;

    protected:
        virtual void OnLocaleChange() override
        {
            float x_offset_1 = 0.0f;
            float x_offset_2 = 0.0f;
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                x_offset_1 = 0.12f;
                x_offset_2 = 0.172f;
                break;
            case Gui::LOCALE_EN_US:
                x_offset_1 = 0.12f;
                x_offset_2 = 0.16f;
                break;
            case Gui::LOCALE_JA_JP:
                x_offset_1 = 0.18f;
                x_offset_2 = 0.235f;
                break;
            default:
                break;
            }
        }

        virtual void OnContentUpdate() override
        {
#ifdef THPRAC_PORTABLE
            if (!Playing()) return;
            int cur_player_type = game->state.character * 2 + game->state.subtype;
            int diff = game->state.difficulty;
#else
            byte cur_player_type = static_cast<byte>((*(int32_t*)(0x4f5828))*2 + (*(int32_t*)(0x4f582c)));
            int32_t diff = *((int32_t*)0x4f5834);
#endif
            auto diff_pl = std::format("{} ({})", S(IGI_DIFF[diff]), S(IGI_PL_14[cur_player_type]));
            auto diff_pl_sz = ImGui::CalcTextSize(diff_pl.c_str());

            ImGui::SetCursorPosX(ImGui::GetWindowSize().x * 0.5f - diff_pl_sz.x * 0.5f);
            ImGui::Text(diff_pl.c_str());



            ImGui::Columns(2);
            float bonus_cnt_space = 0.0f;
            if (g_adv_igi_options.th14_showBonus){
                std::string bonus_cnt = std::format("{}/{}/{}/{}", m05Count, m08Count, m12Count, m16Count);
                float bonus_cnt_sz = ImGui::CalcTextSize(bonus_cnt.c_str()).x;
                std::string cycle_cnt = S(THPRAC_INGAMEINFO_TH14_BONUS_BOMB);
                cycle_cnt += ' ';
                float cycle_cnt_sz = ImGui::CalcTextSize(cycle_cnt.c_str()).x * 5.5f;
                float widthmx = std::max(cycle_cnt_sz, bonus_cnt_sz);
                float width1 = ImGui::GetColumnWidth(1);
                if (width1 < widthmx)
                    ImGui::SetColumnWidth(0, ImGui::GetWindowContentRegionWidth() - widthmx);

                float sz_space = ImGui::CalcTextSize("        ").x;
                bonus_cnt_space = sz_space - bonus_cnt_sz * 0.5f;
                if (bonus_cnt_space < 0.0f)
                    bonus_cnt_space = 0.0f;
            }
            


            ImGui::Text(S(THPRAC_INGAMEINFO_MISS_COUNT));
            ImGui::NextColumn();
            ImGui::Text("%8d", mMissCount);
            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_BOMB_COUNT));
            ImGui::NextColumn();
            ImGui::Text("%8d", mBombCount);
            if (g_adv_igi_options.th14_showItemsCount)
            {
#ifdef THPRAC_PORTABLE
                int n = ItemCount();
#else
                int n = 0;
                DWORD pitems = *(DWORD*)(0x4DB660);
                if (pitems) {
                    DWORD iter = pitems + 0x14;
                    for (int i = 0; i < 0x1258; i++) {
                        int type = *(DWORD*)(iter + 0xBF4);
                        int movement = *(DWORD*)(iter + 0xBF0);
                        if (movement != 0)
                            if (type ==1 || type==2 || type==3)
                                n++;
                        iter += 0xC18;
                    }
                }
#endif
                ImGui::NextColumn();
                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_ITEMS_CNT));
                ImGui::NextColumn();
                ImGui::Text("%8d", n);
            }
            if (g_adv_igi_options.th14_showBonus)
            {
                ImGui::NextColumn();
                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_BONUS_NORMAL));
                ImGui::NextColumn();
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + bonus_cnt_space);

                ImGui::TextColored({ 0.6f, 0.90f, 1.0f, 1.0f }, "%d", m05Count);
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::Text("/");
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::TextColored({ 0.8f, 1.0f, 0.8f, 1.0f }, "%d", m08Count);
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::Text("/");
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::TextColored({ 0.7f, 0.9f, 0.40f, 1.0f }, "%d", m12Count);
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::Text("/");
                ImGui::SameLine(0.0f, 0.0f);
                ImGui::TextColored({ 1.0f, 0.85f, 0.5f, 1.0f }, "%d", m16Count);

                ImGui::NextColumn();
                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_BONUS_20));
                ImGui::NextColumn();
                ImGui::TextColored({ 1.0f, 0.95f, 0.5f, 1.0f }, "%8d", m20Count);
                ImGui::NextColumn();

                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_BONUS_TOTAL));
                ImGui::NextColumn();
#ifdef THPRAC_PORTABLE
                ImGui::Text("%8d", game->economy.th14_special_drop_count);
                ImGui::NextColumn();

                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_EXTEND_COUNT));
                ImGui::NextColumn();
                ImGui::TextColored((game->economy.th14_life_awards >= 49) ? ImVec4(0.5f, 0.5f, 0.5f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f)
                                 , "%8d", game->economy.th14_life_awards);
                ImGui::NextColumn();

                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_BONUS_NEXT));
                ImGui::NextColumn();
                const ImVec4 color_life = { 0.4f, 0.2f, 0.2f, 1.0f };
                const ImVec4 color_bomb = { 0.2f, 0.4f, 0.2f, 1.0f };

                const ImVec4 color_life_next = { 1.0f, 0.6f, 0.6f, 1.0f };
                const ImVec4 color_bomb_next = { 0.5f, 1.0f, 0.5f, 1.0f };
                int cycle = game->economy.th14_special_drop_count % 5;
#else
                ImGui::Text("%8d", *(DWORD*)(0x4F5894));
                ImGui::NextColumn();

                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_EXTEND_COUNT));
                ImGui::NextColumn();
                ImGui::TextColored((*(DWORD*)(0x4F586C) >= 49) ? ImVec4(0.5f, 0.5f, 0.5f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f)
                                 , "%8d", *(DWORD*)(0x4F586C));
                ImGui::NextColumn();

                ImGui::Text(S(THPRAC_INGAMEINFO_TH14_BONUS_NEXT));
                ImGui::NextColumn();
                const ImVec4 color_life = { 0.4f, 0.2f, 0.2f, 1.0f };
                const ImVec4 color_bomb = { 0.2f, 0.4f, 0.2f, 1.0f };

                const ImVec4 color_life_next = { 1.0f, 0.6f, 0.6f, 1.0f };
                const ImVec4 color_bomb_next = { 0.5f, 1.0f, 0.5f, 1.0f };
                int cycle = *(DWORD*)(0x4F5894) % 5;
#endif
                for (int i = 0; i < 4; i++){
                    ImGui::TextColored(cycle == i ? color_bomb_next:color_bomb, "%s ", S(THPRAC_INGAMEINFO_TH14_BONUS_BOMB));
                    ImGui::SameLine(0.0f, 0.0f);
                }
                ImGui::TextColored(cycle == 4 ? color_life_next : color_life, "%s", S(THPRAC_INGAMEINFO_TH14_BONUS_LIFE));
            }
        }

        virtual void OnPreUpdate() override
        {
#ifdef THPRAC_PORTABLE
            if (Playing()) {
                GameUpdateInner(14);
            } else {
            }
            if (*(THOverlay::singleton().mInGameInfo) && Playing()) {
#else
            if (GetMemContent(PLAYER_PTR)) {
                GameUpdateInner(14);
            } else {
            }
            if (*(THOverlay::singleton().mInGameInfo) && GetMemContent(PLAYER_PTR)) {
#endif
                SetPosRel(890.0f / 1280.0f, 560.0f / 960.0f);
                SetSizeRel(360.0f / 1280.0f, 0.0f);
                Open();
            } else {
                Close();
            }
        }

    public:
    };

    class THGuiSP : public Gui::GameGuiWnd {
        THGuiSP() noexcept
        {
            SetFade(0.8f, 0.1f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            OnLocaleChange();
        }
        SINGLETON(THGuiSP)
    public:

        int mState = 0;
#ifdef THPRAC_PORTABLE
        THPRAC_NOINLINE int State(uint32_t spell_id)
        {
#else
        __declspec(noinline) int State()
        {
            uint32_t spell_id;

#endif
            switch (mState) {
            case 0:
#ifndef THPRAC_PORTABLE
                spell_id = GetMemContent(0x4db6a4, GetMemContent(0x4db6a4, 0x28) * 4 + 0x5d70);
#endif
                if (mSpellId != spell_id) {
                    *mPhase = 0;
                    mSpellId = spell_id;
                }
                if (!SpellPhase())
                    return 1;
                SetFade(0.8f, 0.1f);
                Open();
                thPracParam.Reset();
                mState = 1;
                break;
            case 1:
                if (IsOpen()) {
                    if (Gui::InGameInputGetConfirm()) {
                        SetFade(0.8f, 0.1f);
                        Close();

                        // Fill Param
                        thPracParam.mode = 2;
                        thPracParam.phase = *mPhase;

#ifndef THPRAC_PORTABLE
                        // Reset Frame Counter
                        *(int32_t*)(*((int32_t*)0x4db6a4) + 0x2b8) = 0;

#endif
                        mState = 0;

                        return 1;
                    } else if (Gui::InGameInputGet('X')) {
                        mState = 2;
                    }
                }
                break;
            case 2:
                SetFade(0.8f, 0.1f);
                Close();
                if (IsClosed())
                    mState = 0;
            default:
                break;
            }

            return 0;
        }

    protected:
        virtual void OnLocaleChange() override
        {
            SetTitle(S(TH_SPELL_PRAC));
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                SetSizeRel(0.38f, 0.12f);
                SetPosRel(0.35f, 0.45f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_EN_US:
                SetSizeRel(0.38f, 0.12f);
                SetPosRel(0.35f, 0.45f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_JA_JP:
                SetSizeRel(0.38f, 0.12f);
                SetPosRel(0.35f, 0.45f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            default:
                break;
            }
        }
        virtual void OnContentUpdate() override
        {
            ImGui::TextUnformatted(S(TH_SPELL_PRAC));
            ImGui::Separator();

            PracticeMenu();
        }
        const th_glossary_t* SpellPhase()
        {
            if (mSpellId >= 100 && mSpellId <= 103) {
                return TH_SPELL_PHASE1;
            } else if (mSpellId >= 104 && mSpellId <= 107) {
                return TH14_SPELL_4PHASE;
            } else if (mSpellId == 119) {
                return TH14_SPELL_5PHASE;
            }
            return nullptr;
        }
        void PracticeMenu()
        {
            mPhase(TH_PHASE, SpellPhase());
            mNavFocus();
        }

        unsigned int mSpellId = UINT_MAX;

        Gui::GuiCombo mPhase { TH_PHASE };
        Gui::GuiNavFocus mNavFocus { TH_PHASE };
    };

    class THMarisaLaser {
        friend class THAdvOptWnd;
        THMarisaLaser() = default;
        SINGLETON(THMarisaLaser)

    public:
        struct record_t {
            uint32_t stage;
            uint32_t frame;
            uint32_t ordinal;
            float value;
            int fix;

            record_t()
                : stage(0)
                , frame(0)
                , ordinal(0)
                , value(0.0f)
                , fix(0)
            {
            }
            record_t(float _value)
            {
#ifdef THPRAC_PORTABLE
                stage = game->state.stage;
                frame = game->state.frame;
#else
                stage = *(uint32_t*)0x4f58a4;
                frame = *(uint32_t*)0x4f58b0;
#endif
                ordinal = 0;
                value = _value;
                fix = 0;
            }
            record_t(float _value, record_t& last)
            {
#ifdef THPRAC_PORTABLE
                stage = game->state.stage;
                frame = game->state.frame;
#else
                stage = *(uint32_t*)0x4f58a4;
                frame = *(uint32_t*)0x4f58b0;
#endif
                if (stage == last.stage && frame == last.frame)
                    ordinal = last.ordinal + 1;
                else
                    ordinal = 0;
                value = _value;
                fix = 0;
            }
            void Clear()
            {
                stage = frame = ordinal = fix = 0;
                value = 0.0f;
            }
            bool operator==(const record_t& b) const
            {
                return stage == b.stage && frame == b.frame && ordinal == b.ordinal;
            }
            bool operator<(const record_t& b) const
            {
                if (stage < b.stage)
                    return true;
                else if (stage == b.stage) {
                    if (frame < b.frame)
                        return true;
                    else if (frame == b.frame) {
                        if (ordinal < b.ordinal)
                            return true;
                    }
                }
                return false;
            }
            record_t& operator=(record_t& b)
            {
                stage = b.stage;
                frame = b.frame;
                ordinal = b.ordinal;
                value = b.value;
                fix = b.fix;
                return *this;
            }
        };

        bool mOngoing = false;
        int mState = 0;
        std::list<record_t> mRecordsNormal;
        std::list<record_t> mRecordsPlayback;
        std::list<record_t> mRecordsRecover;
        record_t mPrevRecord {};

        void MergePbAndRec()
        {
            if (mRecordsPlayback.size()) {
                for (auto& record : mRecordsPlayback) {
                    auto it = mRecordsRecover.begin();
                    for (; true; ++it) {
                        if (it == mRecordsRecover.end() || record < *it) {
                            mRecordsRecover.insert(it, record);
                            break;
                        } else if (record == *it)
                            break;
                    }
                }
            }
        }
        float GetAltValue(record_t& record, float fallback_value)
        {
            uint32_t value = 0;
            float fvalue;
            int tempFix = record.fix & 0x0000ffff;
            int tempE = (record.fix & 0xffff0000) >> 16;
            switch (TH14_CORRECTION[tempFix]) {
            case TH14_CORRECTION_RECORDED:
                return record.value;
                break;
            case TH14_CORRECTION_ZERO:
                return 0.0f;
                break;
            case TH14_CORRECTION_E_POSITIVE:
                fvalue = 1.0f;
                for (int i = 0; i < tempE; ++i)
                    fvalue *= 10.0f;
                return fvalue;
                break;
            case TH14_CORRECTION_E_NEGATIVE:
                fvalue = -1.0f;
                for (int i = 0; i < tempE; ++i)
                    fvalue *= 10.0f;
                return fvalue;
                break;
            case TH14_CORRECTION_NAN:
                value = 0x7f800001;
                return *(float*)(&value);
                break;
            case TH14_CORRECTION_NAN_SIGNED:
                value = 0xff800001;
                return *(float*)(&value);
                break;
            case TH14_CORRECTION_INF:
                value = 0x7f800000;
                return *(float*)(&value);
                break;
            case TH14_CORRECTION_NINF:
                value = 0xff800000;
                return *(float*)(&value);
                break;
            case TH14_CORRECTION_SN:
                value = 0x00400000;
                return *(float*)(&value);
                break;
            case TH14_CORRECTION_SN_SIGNED:
                value = 0x80400000;
                return *(float*)(&value);
                break;
            default:
                return fallback_value;
            }
        }
        float AccessNormal(record_t& current)
        {
            mRecordsNormal.push_back(current);
            return current.value;
        }
        float AccessPlayback(record_t& current)
        {
            for (auto it = mRecordsPlayback.begin();
                 it != mRecordsPlayback.end();
                 ++it) {
                if (*it == current)
                    return GetAltValue(*it, current.value);
            }
            return current.value;
        }
        float AccessRecover(record_t& current)
        {
            auto it = mRecordsRecover.begin();
            for (; true; ++it) {
                if (it == mRecordsRecover.end() || current < *it) {
                    mRecordsRecover.insert(it, current);
                    return current.value;
                } else if (current == *it) {
                    return GetAltValue(*it, current.value);
                }
            }
            return current.value;
        }

    public:
        THPRAC_NOINLINE uint32_t Access(uint32_t value)
        {
            float _value = *(float*)(&value);
            record_t current(_value, mPrevRecord);
            mPrevRecord = current;

            switch (mState) {
            case 1:
                _value = AccessNormal(current);
                break;
            case 2:
                _value = AccessPlayback(current);
                break;
            case 3:
                _value = AccessRecover(current);
                break;
            default:
                break;
            }

            return *(uint32_t*)(&_value);
        }
    };

#ifdef THPRAC_PORTABLE
    float g_bossMoveDownRange = BOSS_MOVE_DOWN_RANGE_INIT;
#else
    EHOOK_ST(th14_marisa_laser, 0x45286f, 6, {
        if (g_adv_igi_options.th14_fixMarisaBug) {
            *(uint32_t*)(pCtx->Esp + 0x2c) = 0;
        }
        *(uint32_t*)(pCtx->Esp + 0x2c) = THMarisaLaser::singleton().Access(*(uint32_t*)(pCtx->Esp + 0x2c));
    });
    PATCH_ST(th14_all_clear_bonus_1, 0x43708a, "EB0CCCCCCC");
    EHOOK_ST(th14_all_clear_bonus_2, 0x43712c, 7, {
        *(int32_t*)(GetMemAddr(0x4db550, 0x140)) = *(int32_t*)(0x4f5830);
        if (GetMemContent(0x4f58b8) & 0x10) {
            typedef void (*PScoreFunc)();
            PScoreFunc a = (PScoreFunc)0x449f20;
            a();
            pCtx->Eip = 0x43708f;
        }
    });
    EHOOK_ST(th14_all_clear_bonus_3, 0x43719f, 7, {
        *(int32_t*)(GetMemAddr(0x4db550, 0x140)) = *(int32_t*)(0x4f5830);
        if (GetMemContent(0x4f58b8) & 0x10) {
            *(int32_t*)(GetMemAddr(0x4db550, 0x140)) = *(int32_t*)(0x4f5830);
            typedef void (*PScoreFunc)();
            PScoreFunc a = (PScoreFunc)0x449f20;
            a();
            pCtx->Eip = 0x43708f;
        }
    });
    HOOKSET_DEFINE(th14_master_disable)
    PATCH_DY(th14_master_disable1a, 0x41CAD9, "eb")
    PATCH_DY(th14_master_disable1b, 0x41CAB4, "eb")
    PATCH_DY(th14_master_disable1c, 0x41CA0F, "00")
    HOOKSET_ENDDEF()

    float g_bossMoveDownRange = BOSS_MOVE_DOWN_RANGE_INIT;
    EHOOK_ST(th14_bossmovedown, 0x0042725B,5,{
        float* y_pos = (float*)(pCtx->Edi + 0x3F64);
        float* y_range = (float*)(pCtx->Edi + 0x3F6C);
        float y_max = (*y_pos) + (*y_range) * 0.5f;
        float y_min2 = y_max - (*y_range) * (1.0f - g_bossMoveDownRange);
        *y_pos = (y_max + y_min2) * 0.5f;
        *y_range = (y_max - y_min2);
    });

#endif
    class THAdvOptWnd : public Gui::PPGuiWnd {
        SINGLETON(THAdvOptWnd)
    public:
        bool forceBossMoveDown = false;
    private:
        // Option Related Functions
#ifdef THPRAC_PORTABLE
        void FpsInit()
        {
            mOptCtx.fps_status = 2;
            mOptCtx.fps_replay_slow = 15;
            mOptCtx.fps_replay_fast = 480;
        }
        void FpsSet()
        {
            mOptCtx.fps_dbl = 1.0 / mOptCtx.fps;
        }
#else
        void MasterDisableInit()
        {
            for (int i = 0; i < 3; i++)
                th14_master_disable[i].Setup();
            for (int i = 0; i < 3; i++)
                th14_master_disable[i].Toggle(g_adv_igi_options.disable_master_autoly);
        }
        void FpsInit()
        {
            if ((mOptCtx.vpatch_base = (uintptr_t)GetModuleHandleW(L"openinputlagpatch.dll")) != NULL) {
                OILPInit(mOptCtx);
            } else {
                mOptCtx.vpatch_base = (int32_t)GetModuleHandleW(L"vpatch_th14.dll");
                if (mOptCtx.vpatch_base) {
                    uint64_t hash[2];
                    CalcFileHash(L"vpatch_th14.dll", hash);

                    bool vp_valid = hash[0] == 16763243947833835441ll && hash[1] == 14013686233300952408ll;
                    if (hash[0] == 5864489015760801383ll && hash[1] == 8525349857717864816ll) {
                        vp_valid = true;
                        if (MessageBoxW(
                                *(HWND*)WINDOW_PTR,
                                L"Old version of vpatch detected. Do you want to download the newest version?",
                                L"thprac: warning",
                                MB_ICONWARNING | MB_YESNO)
                            == IDYES) {
                            ShellExecuteW(NULL, NULL, L"https://maribelhearn.com/mirror/VsyncPatch.zip", NULL, NULL, SW_SHOW);
                        }
                    }

                    if (vp_valid && *(int32_t*)(mOptCtx.vpatch_base + 0x42fbc) == 0) {
                        mOptCtx.fps_status = 2;
                        mOptCtx.fps = *(int32_t*)(mOptCtx.vpatch_base + 0x42fcc);
                    } else if (!vp_valid) {
                        mOptCtx.fps_status = -1;
                    }
                } else if (*(uint8_t*)0x4d9159 == 3) {
                    mOptCtx.fps_status = 1;

                    DWORD oldProtect;
                    VirtualProtect((void*)0x46a792, 4, PAGE_EXECUTE_READWRITE, &oldProtect);
                    *(double**)0x46a792 = &mOptCtx.fps_dbl;
                    VirtualProtect((void*)0x46a792, 4, oldProtect, &oldProtect);
                } else
                    mOptCtx.fps_status = 0;
            }
        }
        void FpsSet()
        {
            if (mOptCtx.fps_status == 3) {
                mOptCtx.oilp_set_game_fps(mOptCtx.fps);
                mOptCtx.oilp_set_replay_skip_fps(mOptCtx.fps_replay_fast);
                mOptCtx.oilp_set_replay_slow_fps(mOptCtx.fps_replay_slow);
            } else if (mOptCtx.fps_status == 1) {
                mOptCtx.fps_dbl = 1.0 / (double)mOptCtx.fps;
            } else if (mOptCtx.fps_status == 2) {
                *(int32_t*)(mOptCtx.vpatch_base + 0x40a34) = mOptCtx.fps;
                *(int32_t*)(mOptCtx.vpatch_base + 0x42fcc) = mOptCtx.fps;
            }
        }
        void GameplayInit()
        {
            th14_all_clear_bonus_1.Setup();
            th14_all_clear_bonus_2.Setup();
            th14_all_clear_bonus_3.Setup();
        }
        void GameplaySet()
        {
            th14_all_clear_bonus_1.Toggle(mOptCtx.all_clear_bonus);
            th14_all_clear_bonus_2.Toggle(mOptCtx.all_clear_bonus);
            th14_all_clear_bonus_3.Toggle(mOptCtx.all_clear_bonus);
        }

#endif
        void MarisaLaserInit()
        {
            THMarisaLaser::singleton();
            THMarisaLaser::singleton().mState = g_adv_igi_options.th14_laserRepRepair ? 1 : 0;

#ifndef THPRAC_PORTABLE
            th14_marisa_laser.Setup();

            wchar_t appdata[MAX_PATH];
            GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
            mRepDir = appdata;
            mRepDir += L"\\ShanghaiAlice\\th14\\replay\\";
#endif
        }
        bool MarisaLaserMenu()
        {
            auto thMarisaLaser = &THMarisaLaser::singleton();
            bool wndFocus = true;
            ImGui::PushTextWrapPos();
            ImGui::PushItemWidth(GetRelWidth(0.25f));
            if (mLock)
                ImGui::BeginDisabled();
            ImGui::ComboSectionsDefault(S(TH14_MODE), &(thMarisaLaser->mState), TH14_MODE_COMBO, Gui::LocaleGetCurrentGlossary(), "");
            if (ImGui::IsPopupOpen(S(TH14_MODE))) {
                wndFocus = false;
            }
            ImGui::PopItemWidth();
            if (mLock) {
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::TextUnformatted(S(TH14_LOCKED));
            }

            if (thMarisaLaser->mState == 0) {
                ImGui::TextUnformatted(S(TH14_MODE_NONE_DESC));
            } else if (thMarisaLaser->mState == 1) {
                ImGui::TextUnformatted(S(TH14_MODE_NORMAL_DESC));
            } else if (thMarisaLaser->mState == 2) {
                ImGui::TextUnformatted(S(TH14_MODE_PLAYBACK_DESC));
                if (mRepName[0]) {
                    ImGui::Text(S(TH_REPFIX_SELECTED), mRepName);
                    if (thMarisaLaser->mRecordsPlayback.size()) {
                        int i = 1;
                        for (auto& record : thMarisaLaser->mRecordsPlayback) {
                            int tempFix = record.fix & 0x0000ffff;
                            int tempE = (record.fix & 0xffff0000) >> 16;

                            if (TH14_CORRECTION[tempFix] == TH14_CORRECTION_E_POSITIVE || TH14_CORRECTION[tempFix] == TH14_CORRECTION_E_NEGATIVE) {
                                ImGui::Text(S(TH14_RECORD_E), i++, record.stage, record.frame, *(uint32_t*)&(record.value),
                                    TH14_CORRECTION[tempFix] == TH14_CORRECTION_E_POSITIVE ? "" : "-", tempE);
                            } else {
                                ImGui::Text(S(TH14_RECORD), i++, record.stage, record.frame, *(uint32_t*)&(record.value));
                                ImGui::SameLine(0.0f, 0.0f);
                                ImGui::TextUnformatted(S(TH14_CORRECTION[tempFix]));
                            }
                        }
                    } else {
                        ImGui::TextUnformatted(S(TH14_REPLAY_NO_RECORDS));
                    }
                } else {
                    ImGui::TextUnformatted(S(TH_REPFIX_SELECTED_NONE));
                }
#ifdef THPRAC_PORTABLE
                ImGui::TextUnformatted(S(TH14_MODE_RECOVER_DESC));
                if (ImGui::Button(S(TH_REPFIX_SAVE)) && mRepName[0])
                    SaveReplayInternal();
#else
                // TODO: Replay info
            } else if (thMarisaLaser->mState == 3) {
                ImGui::TextUnformatted(S(TH14_MODE_RECOVER_DESC));

                if (ImGui::Button(S(TH_REPFIX_SAVE))) {
                    if (mRepName[0]) {
                        std::wstring rep;
                        rep = mRepDir;
                        rep += mRepName;
                        SaveReplayInternal(rep.c_str());
                    }
                }
#endif
                ImGui::SameLine();
                if (ImGui::Button(S(TH14_LOAD)) && mRepName[0])
                    thMarisaLaser->MergePbAndRec();
                ImGui::SameLine();
                if (ImGui::Button(S(TH14_CLEAR_RECORDS)))
                    thMarisaLaser->mRecordsRecover.clear();
                ImGui::SameLine();
                if (mRepName[0])
                    ImGui::Text(S(TH_REPFIX_SELECTED), mRepName);
                else
                    ImGui::TextUnformatted(S(TH_REPFIX_SELECTED_NONE));

                ImGui::Separator();
                auto it = thMarisaLaser->mRecordsRecover.begin();
                if (it == thMarisaLaser->mRecordsRecover.end())
                    ImGui::TextUnformatted(S(TH14_NO_RECORDS));
                else {
                    int i = 1;
                    for (; it != thMarisaLaser->mRecordsRecover.end(); ++i) {
                        ImGui::Text(S(TH14_RECORD), i, it->stage, it->frame, *(uint32_t*)&(it->value));

                        int tempFix = it->fix & 0x0000ffff;
                        int tempE = (it->fix & 0xffff0000) >> 16;

                        ImGui::SameLine();
                        auto needInputBox = TH14_CORRECTION[tempFix] == TH14_CORRECTION_E_POSITIVE || TH14_CORRECTION[tempFix] == TH14_CORRECTION_E_NEGATIVE;
                        if (needInputBox)
                            ImGui::PushItemWidth(GetRelWidth(0.13f));
                        else
                            ImGui::PushItemWidth(GetRelWidth(0.27f));
                        std::snprintf(mTempStr, sizeof(mTempStr), "##%s_%d", S(TH14_CORRECTION_VALUE), i);
                        ImGui::ComboSectionsDefault(mTempStr, &tempFix, TH14_CORRECTION, Gui::LocaleGetCurrentGlossary(), "");
                        if (ImGui::IsPopupOpen(mTempStr)) {
                            wndFocus = false;
                        }
                        if (needInputBox) {
                            ImGui::SameLine();
                            std::snprintf(mTempStr, sizeof(mTempStr), "##e_%d", i);
                            ImGui::InputInt(mTempStr, &tempE, 1, 1, ImGuiInputTextFlags_CharsDecimal);
                            if (tempE > 38)
                                tempE = 38;
                            else if (tempE < 0)
                                tempE = 0;
                        }
                        it->fix = tempFix | (tempE << 16);
                        ImGui::PopItemWidth();

                        ImGui::SameLine();
                        std::snprintf(mTempStr, sizeof(mTempStr), "%s##%d", S(TH14_DELETE), i);
                        if (ImGui::Button(mTempStr))
                            it = thMarisaLaser->mRecordsRecover.erase(it);
                        else
                            ++it;
                    }
                }
            }
            ImGui::PopTextWrapPos();

            return wndFocus;
        }
#ifdef THPRAC_PORTABLE
        bool SaveReplayInternal();
        void WriteRecords(std::vector<uint8_t>& out, bool repair);
#else
        bool LoadReplayInternal(const wchar_t* rep_path)
        {
            auto thMarisaLaser = &THMarisaLaser::singleton();
            DWORD repMagic, bytesRead;
            auto repFile = CreateFileW(rep_path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (repFile == INVALID_HANDLE_VALUE)
                return false;
            defer(CloseHandle(repFile));

            SetFilePointer(repFile, 0, nullptr, FILE_BEGIN);

            if (ReadFile(repFile, &repMagic, 4, &bytesRead, nullptr) && bytesRead == 4) {
                DWORD userPtr, userMagic, userLength, userNo;
                SetFilePointer(repFile, 12, nullptr, FILE_BEGIN);
                if (ReadFile(repFile, &userPtr, 4, &bytesRead, nullptr)  && bytesRead == 4) {
                    SetFilePointer(repFile, userPtr, nullptr, FILE_BEGIN);
                    while (true) {
                        if (!ReadFile(repFile, &userMagic, 4, &bytesRead, nullptr) || bytesRead != 4 || userMagic != 'RESU')
                            break;
                        if (!ReadFile(repFile, &userLength, 4, &bytesRead, nullptr) || bytesRead != 4)
                            break;
                        if (!ReadFile(repFile, &userNo, 4, &bytesRead, nullptr) || bytesRead != 4)
                            break;

                        if (userNo == 'RCER') {
                            if (userLength - 12 > 0 && (userLength - 12) % sizeof(THMarisaLaser::record_t) == 0) {
                                void* dataBuffer = malloc(userLength - 12);
                                if (!dataBuffer)
                                    return false;
                                defer(free(dataBuffer));
                                memset(dataBuffer, 0, userLength - 12);
                                if (ReadFile(repFile, dataBuffer, userLength - 12, &bytesRead, nullptr) && (bytesRead == userLength - 12)) {
                                    THMarisaLaser::record_t* p_rec = (THMarisaLaser::record_t*)dataBuffer;
                                    size_t count = (userLength - 12) / sizeof(THMarisaLaser::record_t);
                                    thMarisaLaser->mRecordsPlayback.clear();
                                    for (size_t i = 0; i < count; ++i, ++p_rec)
                                        thMarisaLaser->mRecordsPlayback.push_back(*p_rec);
                                }
                                return bytesRead == userLength - 12;
                            }
                        } else {
                            SetFilePointer(repFile, userLength - 12, nullptr, FILE_CURRENT);
                        }
                    }
                }
            }

            return false;
        }
        bool SaveReplayInternal(const wchar_t* rep_path)
        {
            auto thMarisaLaser = &THMarisaLaser::singleton();
            DWORD bytesProcessed;
            auto repFile = CreateFileW(rep_path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (repFile == INVALID_HANDLE_VALUE) {
                MsgBox(MB_ICONERROR | MB_OK, S(TH_ERROR), S(TH_REPFIX_SAVE_ERROR_SRC), nullptr, *(HWND*)WINDOW_PTR);
                return false;
            }
            auto repSize = GetFileSize(repFile, nullptr);
            auto repBuffer = malloc(repSize);
            if (!repBuffer) {
                CloseHandle(repFile);
                return false;
            }
            if (!ReadFile(repFile, repBuffer, repSize, &bytesProcessed, nullptr)) {
                CloseHandle(repFile);
                free(repBuffer);
                return false;
            }
            CloseHandle(repFile);

            std::list<THMarisaLaser::record_t>* records = (thMarisaLaser->mState == 3) ? &thMarisaLaser->mRecordsRecover : &thMarisaLaser->mRecordsNormal;
            auto dataSize = records->size() * sizeof(THMarisaLaser::record_t) + 12;
            auto dataBuffer = malloc(dataSize);
            if (!dataBuffer)
                return false;
            defer(free(dataBuffer));
            memset(dataBuffer, 0, dataSize);
            *(uint32_t*)((int)dataBuffer) = 'RESU';
            *(uint32_t*)((int)dataBuffer + 4) = dataSize;
            *(uint32_t*)((int)dataBuffer + 8) = 'RCER';
            THMarisaLaser::record_t* p_rec = (THMarisaLaser::record_t*)((int)dataBuffer + 12);
            auto i_rec = records->begin();
            for (unsigned int i = 0; i < records->size(); ++i, ++p_rec, ++i_rec)
                *p_rec = *i_rec;

            OPENFILENAMEW ofn;
            wchar_t szFile[MAX_PATH] = L"th14_ud----.rpy";
            ZeroMemory(&ofn, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = *(HWND*)WINDOW_PTR;
            ofn.lpstrFile = szFile;
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrFilter = L"Replay File\0*.rpy\0";
            ofn.nFilterIndex = 1;
            ofn.lpstrFileTitle = nullptr;
            ofn.nMaxFileTitle = 0;
            ofn.lpstrInitialDir = mRepDir.c_str();
            ofn.lpstrDefExt = L".rpy";
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
            if (GetSaveFileNameW(&ofn)) {
                auto outputFile = CreateFileW(szFile, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (outputFile == INVALID_HANDLE_VALUE) {
                    MsgBox(MB_ICONERROR | MB_OK, S(TH_ERROR), S(TH_REPFIX_SAVE_ERROR_DEST), nullptr, ofn.hwndOwner);
                    return false;
                }
                SetFilePointer(outputFile, 0, nullptr, FILE_BEGIN);
                SetEndOfFile(outputFile);
                WriteFile(outputFile, repBuffer, repSize, &bytesProcessed, nullptr);
                if (records->size())
                    WriteFile(outputFile, dataBuffer, dataSize, &bytesProcessed, nullptr);
                CloseHandle(outputFile);

                MsgBox(MB_ICONINFORMATION | MB_OK, S(TH_REPFIX_SAVE_SUCCESS), S(TH_REPFIX_SAVE_SUCCESS_DESC), utf16_to_utf8(szFile).c_str(), ofn.hwndOwner);
            }

            return true;
        }

#endif
        THAdvOptWnd() noexcept
        {
            SetWndFlag(ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
            SetFade(0.8f, 0.8f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);

            InitUpdFunc([&]() { ContentUpdate(); },
                [&]() { LocaleUpdate(); },
                [&]() {},
                []() {});

            OnLocaleChange();
            FpsInit();
#ifdef THPRAC_PORTABLE
            MarisaLaserInit();
#else
            GameplayInit();
            MarisaLaserInit();
            MasterDisableInit();
            th14_bossmovedown.Setup();
#endif
        }
        

    public:
        void FpsUpd()
        {
#ifdef THPRAC_PORTABLE
            FPSHelper(mOptCtx, THGuiRep::singleton().mRepStatus, true, false,
                [](int32_t fps) { Sdl::interval = 1.0 / std::max(1, fps); });
#endif
        }
        bool AllClearBonus() const { return mOptCtx.all_clear_bonus; }
        THPRAC_NOINLINE static bool StaticUpdate()
        {
            auto& advOptWnd = THAdvOptWnd::singleton();

            if (Gui::GetChordPressed(Gui::GetAdvancedMenuChord())) {
                if (advOptWnd.IsOpen())
                    advOptWnd.Close();
                else
                    advOptWnd.Open();
            }
            advOptWnd.Update();

            return advOptWnd.IsOpen();
        }

        THPRAC_NOINLINE void ToggleLock(bool lock)
        {
            auto thMarisaLaser = &THMarisaLaser::singleton();
            mLock = lock;
#ifndef THPRAC_PORTABLE
            th14_marisa_laser.Toggle(lock && thMarisaLaser->mState);
#endif
            if (lock) {
                thMarisaLaser->mRecordsNormal.clear();
                thMarisaLaser->mPrevRecord.Clear();
            }
        }
#ifdef THPRAC_PORTABLE
        std::vector<uint8_t> sourceReplay;
        void SelectReplay(std::span<const uint8_t> data);
#else
        __declspec(noinline) void SelectReplay()
        {
            uint32_t index = GetMemContent(0x4db6a4, 0x5aec);
            std::wstring repName = mb_to_utf16((char*)GetMemAddr(0x4db6a4, index * 4 + 0x5af4, 0x220), 932);
            wcscpy_s(mRepName, repName.c_str());

            std::wstring rep = mRepDir;
            rep += repName;
            LoadReplayInternal(rep.c_str());
        }
        __declspec(noinline) void DeselectReplay()
        {
            auto thMarisaLaser = &THMarisaLaser::singleton();
            mRepName[0] = 0;
            thMarisaLaser->mRecordsPlayback.clear();
        }
        __declspec(noinline) void SaveReplay(const wchar_t* rep_path)
        {
            auto thMarisaLaser = &THMarisaLaser::singleton();
            if (thMarisaLaser->mState == 1 && *(int32_t*)0x4f5828 == 1 && thMarisaLaser->mRecordsNormal.size())
                SaveReplayInternal(rep_path);
        }

#endif
    protected:
        void LocaleUpdate()
        {
            SetTitle("AdvOptMenu");
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.0f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_EN_US:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.0f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_JA_JP:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.0f);
                SetAutoSpacing(true);
                break;
            default:
                break;
            }
        }
        void ContentUpdate()
        {
            bool wndFocus = true;

            ImGui::TextUnformatted(S(TH_ADV_OPT));
            ImGui::Separator();
            ImGui::BeginChild("Adv. Options", ImVec2(0.0f, 0.0f));

            if (BeginOptGroup<TH_GAME_SPEED>()) {
                if (GameFPSOpt(mOptCtx))
                    FpsSet();
                EndOptGroup();
            }
            if (BeginOptGroup<TH_GAMEPLAY>()) {
                DisableKeyOpt();
                KeyHUDOpt();
                InfLifeOpt();
                ImGui::Checkbox(S(THPRAC_TH14_FORCE_FIX_BUG), &(g_adv_igi_options.th14_fixMarisaBug));
                ImGui::SameLine();
                HelpMarker(S(THPRAC_TH14_FORCE_FIX_BUG_DESC));

                ImGui::Checkbox(S(THPRAC_INGAMEINFO_TH14_SHOW_BONUS), &(g_adv_igi_options.th14_showBonus));
                ImGui::Checkbox(S(THPRAC_INGAMEINFO_TH14_SHOW_ITEMS), &(g_adv_igi_options.th14_showItemsCount));
                ImGui::Checkbox(S(THPRAC_INGAMEINFO_TH14_SHOW_DROP_BAR), &(g_adv_igi_options.th14_showDropBar));
                ImGui::SameLine();
                HelpMarker(S(THPRAC_INGAMEINFO_ADV_DESC1));
                ImGui::SameLine();
                HelpMarker(S(THPRAC_INGAMEINFO_ADV_DESC2));

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH_BOSS_FORCE_MOVE_DOWN), &forceBossMoveDown);
#else
                if (ImGui::Checkbox(S(TH_BOSS_FORCE_MOVE_DOWN), &forceBossMoveDown)) {
                    th14_bossmovedown.Toggle(forceBossMoveDown);
                }
#endif
                ImGui::SameLine();
                HelpMarker(S(TH_BOSS_FORCE_MOVE_DOWN_DESC));
                ImGui::SameLine();
                ImGui::SetNextItemWidth(180.0f);
                if (ImGui::DragFloat(S(TH_BOSS_FORCE_MOVE_DOWN_RANGE), &g_bossMoveDownRange, 0.002f, 0.0f, 1.0f))
                    g_bossMoveDownRange = std::clamp(g_bossMoveDownRange, 0.0f, 1.0f);
                ImGui::Checkbox(S(THPRAC_SHOW_BULLET_HITBOX), &g_show_bullet_hitbox);
                

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH_DISABLE_MASTER), &g_adv_igi_options.disable_master_autoly);
#else
                if (ImGui::Checkbox(S(TH_DISABLE_MASTER), &g_adv_igi_options.disable_master_autoly)) {
                    for (int i = 0; i < 3; i++)
                        th14_master_disable[i].Toggle(g_adv_igi_options.disable_master_autoly);
                }
#endif
                ImGui::SameLine();
                HelpMarker(S(TH_DISABLE_MASTER_DESC));
                ImGui::Checkbox(S(TH_ENABLE_LOCK_TIMER), &g_adv_igi_options.enable_lock_timer_autoly);

#ifdef THPRAC_PORTABLE
                GameplayOpt(mOptCtx);
#else
                if (GameplayOpt(mOptCtx))
                    GameplaySet();
#endif
                EndOptGroup();
            }
            if (BeginOptGroup<TH14_MARISA_LASER>()) {
                wndFocus &= MarisaLaserMenu();
                EndOptGroup();
            }
            InGameReactionTestOpt();
            AboutOpt("Nylilsa & InceRabbit (for making the video about Marisa's replay desync bug, and for sharing the replay)\n......and you!");
            ImGui::EndChild();
            if (wndFocus)
                ImGui::SetWindowFocus();
        }

        adv_opt_ctx mOptCtx;
        int mMode = 0;
        char mTempStr[128];
        bool mRecording = false;
        bool mLock = false;
        wchar_t mRepName[64]{};
        std::wstring mRepDir;
        wchar_t _title[256];
        wchar_t _msg[256];
        wchar_t _msg2[256];
    };

    void ECLJump(ECLHelper& ecl, unsigned int start, unsigned int dest, int at_frame, int ecl_time = 0)
    {
        ecl.SetPos(start);
        ecl << ecl_time << 0x0018000C << 0x02ff0000 << 0x00000000 << dest - start << at_frame;
    }
    constexpr unsigned int st7PostMaple = 0x7778;
    THPRAC_NOINLINE void THStageWarp(ECLHelper& ecl, int stage, int portion)
    {
        if (stage == 1) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x689c, 0x6ae8, 60, 90); // 0x6b4c
                ECLJump(ecl, 0x40e4, 0x4118, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x689c, 0x6ae8, 60, 90); // 0x6b4c
                ECLJump(ecl, 0x40e4, 0x414c, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x689c, 0x6b4c, 60, 90);
                break;
            case 5:
                ECLJump(ecl, 0x689c, 0x6b4c, 60, 90);
                ECLJump(ecl, 0x41e8, 0x4218, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 2) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x4f30, 0x51c4, 60, 90); // 0x51e4, 0x5218
                ECLJump(ecl, 0x3004, 0x3038, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x4f30, 0x51c4, 60, 90); // 0x51e4, 0x5218
                ECLJump(ecl, 0x3004, 0x306c, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x4f30, 0x51e4, 60, 90); // 0x5218
                ECLJump(ecl, 0x31c8, 0x3220, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x4f30, 0x5218, 60, 30);
                break;
            case 6:
                ECLJump(ecl, 0x4f30, 0x5218, 60, 90);
                ECLJump(ecl, 0x3118, 0x3160, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 3) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x648c, 0x6720, 60, 90); // 0x6740, 0x6774
                ECLJump(ecl, 0x21f4, 0x2228, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x648c, 0x6720, 60, 30); // 0x6740, 0x6774
                ECLJump(ecl, 0x21f4, 0x2290, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x648c, 0x6740, 60, 90); // 0x6774
                ECLJump(ecl, 0x23c4, 0x241c, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x648c, 0x6774, 60, 30);
                break;
            case 6:
                ECLJump(ecl, 0x648c, 0x6774, 60, 90);
                ECLJump(ecl, 0x22f8, 0x233c, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 4) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x97f8, 0x9ab4, 60, 90); // 0x9ae4, 0x9b18
                ECLJump(ecl, 0x5090, 0x50c4, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x97f8, 0x9ab4, 60, 90); // 0x9ae4, 0x9b18
                ECLJump(ecl, 0x5090, 0x50f8, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x97f8, 0x9ab4, 60, 90); // 0x9ae4, 0x9b18
                ECLJump(ecl, 0x5090, 0x512c, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x97f8, 0x9ae4, 60, 90); // 0x9b18
                ECLJump(ecl, 0x5240, 0x53c0, 0, 0);
                break;
            case 6:
                ECLJump(ecl, 0x97f8, 0x9b18, 60, 30);
                break;
            case 7:
                ECLJump(ecl, 0x97f8, 0x9b18, 60, 90);
                ECLJump(ecl, 0x5194, 0x51d8, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 5) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x8654, 0x8910, 60, 90); // 0x8940, 0x8988
                ECLJump(ecl, 0x2784, 0x27b8, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x8654, 0x8910, 60, 90); // 0x8940, 0x8988
                ECLJump(ecl, 0x2784, 0x27ec, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x8654, 0x8910, 60, 90); // 0x8940, 0x8988
                ECLJump(ecl, 0x2784, 0x2820, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x8654, 0x8988, 60, 90);
                break;
            case 6:
                ECLJump(ecl, 0x8654, 0x8988, 60, 90);
                ECLJump(ecl, 0x2888, 0x28dc, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 6) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x79d0, 0x7bb8, 60, 90);
                ECLJump(ecl, 0x2bc0, 0x2bf4, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x79d0, 0x7bb8, 60, 90);
                ECLJump(ecl, 0x2bc0, 0x2c28, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x79d0, 0x7bb8, 60, 90);
                ECLJump(ecl, 0x2bc0, 0x2c5c, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 7) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, st7PostMaple, 0x7a34, 60, 90); // 0x7aac, 0x7acc
                ECLJump(ecl, 0x36ac, 0x36e0, 0, 0);
                break;
            case 3:
                ECLJump(ecl, st7PostMaple, 0x7a34, 60, 50); // 0x7aac, 0x7acc
                ECLJump(ecl, 0x36ac, 0x3714, 0, 0);
                break;
            case 4:
                ECLJump(ecl, st7PostMaple, 0x7a34, 60, 90); // 0x7aac, 0x7acc
                ECLJump(ecl, 0x36ac, 0x3748, 0, 0);
                break;
            case 5:
                ECLJump(ecl, st7PostMaple, 0x7aac, 60, 90); // 0x7acc
                ecl << pair{0x4cf8, 0};
                break;
            case 6:
                ECLJump(ecl, st7PostMaple, 0x7acc, 60, 90);
                break;
            case 7:
                ECLJump(ecl, st7PostMaple, 0x7acc, 60, 10);
                ECLJump(ecl, 0x37b0, 0x37f4, 0, 0);
                break;
            case 8:
                ECLJump(ecl, st7PostMaple, 0x7acc, 60, 90);
                ECLJump(ecl, 0x37b0, 0x3828, 0, 0);
                break;
            case 9:
                ECLJump(ecl, st7PostMaple, 0x7acc, 60, 90);
                ECLJump(ecl, 0x37b0, 0x385c, 0, 0);
                break;
            default:
                break;
            }
        }
    }
    THPRAC_NOINLINE void THPatch(ECLHelper& ecl, th_sections_t section)
    {
        auto st6_boss = [&](int std_id) {
            ECLJump(ecl, 0x79d0, 0x2aa0, 0); // Jump to 630
            ecl << pair{0x2ab0, std_id}; // 630 Param
            ECLJump(ecl, 0x2ab4, 0x7c68, 60); // Jump to MainBoss
            ecl.SetFile(3);
            ecl << pair{0x4a0, (int16_t)0}; // Disable 630
        };

        constexpr unsigned int st7BossCreateCall = 0x7b38;
        constexpr unsigned int st7bsPrePushSpellID = 0x790;
        constexpr unsigned int st7bsPostNotSpellPracCheck = 0x830;
        constexpr unsigned int st7bsSpellHealthVal = 0x830 + 0x10;
        constexpr unsigned int st7bsSpellSubCallOrd = 0x844 + 0x1c;

        switch (section) {
        case THPrac::TH14::TH14_ST1_MID1:
            ECLJump(ecl, 0x689c, 0x6b08, 60);
            break;
        case THPrac::TH14::TH14_ST1_MID2:
            ECLJump(ecl, 0x689c, 0x6b08, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x478, 0x560, 0);
            ecl << pair{0x38c, (int16_t)0};
            break;
        case THPrac::TH14::TH14_ST1_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x689c, 0x6b94, 60);
            else
                ECLJump(ecl, 0x689c, 0x6bbc, 60);
            break;
        case THPrac::TH14::TH14_ST1_BOSS2:
            ECLJump(ecl, 0x689c, 0x6bbc, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x400, 0x4e8, 0); // Utilize Spell Practice Jump
            ecl << pair{0x4f8, 1500}; // Set Health
            ecl << pair{0x518, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x1aa4, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST1_BOSS3:
            ECLJump(ecl, 0x689c, 0x6bbc, 60);
            ecl.SetFile(2);
            ecl << pair{0x638, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x1028, (int16_t)0 } << pair { 0x1158, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x12e4, 0} << pair{0x12d0, 0}; // Change Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST1_BOSS4:
            ECLJump(ecl, 0x689c, 0x6bbc, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x400, 0x4e8, 0); // Utilize Spell Practice Jump
            ecl << pair{0x4f8, 1900}; // Set Health
            ecl << pair{0x518, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x2cbc, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST2_MID1:
            ECLJump(ecl, 0x4f30, 0x51e4, 60);
            break;
        case THPrac::TH14::TH14_ST2_MID2:
            ECLJump(ecl, 0x4f30, 0x51e4, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x3fc, 0x4e4, 0);
            ecl << pair{0xdf8, (int16_t)0};
            break;
        case THPrac::TH14::TH14_ST2_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x4f30, 0x524c, 60);
            else
                ECLJump(ecl, 0x4f30, 0x5274, 60);
            break;
        case THPrac::TH14::TH14_ST2_BOSS2:
            ECLJump(ecl, 0x4f30, 0x5274, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x4e4, 0x5cc, 0); // Utilize Spell Practice Jump
            ecl << pair{0x5dc, 1400}; // Set Health
            ecl << pair{0x5fc, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x2678, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST2_BOSS3:
            ECLJump(ecl, 0x4f30, 0x5274, 60);
            ecl.SetFile(3);
            ecl << pair{0x800, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x13d4, (int16_t)0 } << pair { 0x1518, (int16_t)0 }; // Disable Item Drops & SE
            break;
        case THPrac::TH14::TH14_ST2_BOSS4:
            ECLJump(ecl, 0x4f30, 0x5274, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x4e4, 0x5cc, 0); // Utilize Spell Practice Jump
            ecl << pair{0x5dc, 1900}; // Set Health
            ecl << pair{0x5fc, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x3410, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST2_BOSS5:
            ECLJump(ecl, 0x4f30, 0x5274, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x4e4, 0x5cc, 0); // Utilize Spell Practice Jump
            ecl << pair{0x5dc, 2100}; // Set Health
            ecl << pair{0x5fc, (int8_t)0x33}; // Set Spell Ordinal
            break;
        case THPrac::TH14::TH14_ST3_MID1:
            ECLJump(ecl, 0x648c, 0x6740, 60);
            break;
        case THPrac::TH14::TH14_ST3_MID2_EN:
            ECLJump(ecl, 0x648c, 0x6740, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x520, 0x614, 0);
            ECLJump(ecl, 0x664, 0xc88, 0);
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0xcc8, (int16_t)0 } << pair { 0xe24, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0xf68, 0} << pair{0xf54, 0}; // Change Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST3_MID2_HL:
            ECLJump(ecl, 0x648c, 0x6740, 60);
            ecl.SetFile(2);
            switch (thPracParam.phase) {
            default:
            case 0:
                break;
            case 1:
                ecl << pair { 0x1718,(int16_t)542};
                break;
            }
            ECLJump(ecl, 0x404, 0x4ec, 0);
            break;
        case THPrac::TH14::TH14_ST3_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x648c, 0x67a8, 60);
            else
                ECLJump(ecl, 0x648c, 0x67d0, 60);
            break;
        case THPrac::TH14::TH14_ST3_BOSS2:
            ECLJump(ecl, 0x648c, 0x67d0, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x458, 0x540, 0); // Utilize Spell Practice Jump
            ecl << pair{0x550, 1600}; // Set Health
            ecl << pair{0x570, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x20f0, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST3_BOSS3:
            ECLJump(ecl, 0x648c, 0x67d0, 60);
            ecl.SetFile(3);
            ecl << pair{0x774, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0xe7c, (int16_t)0 } << pair { 0xfc0, (int16_t)0 } << pair { 0x1134, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x10b0, 59} << pair{0x1154, 20} << pair{0x112c, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST3_BOSS4:
            ECLJump(ecl, 0x648c, 0x67d0, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x458, 0x540, 0); // Utilize Spell Practice Jump
            ecl << pair{0x550, 2100}; // Set Health
            ecl << pair{0x570, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x38c4, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST3_BOSS5:
            ECLJump(ecl, 0x648c, 0x67d0, 60);
            ecl.SetFile(3);
            ecl << pair{0x774, (int8_t)0x33}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x1790, (int16_t)0 } << pair { 0x18d4, (int16_t)0 } << pair { 0x1a48, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x19c4, 59} << pair{0x1a68, 20} << pair{0x1a40, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST3_BOSS6:
            ECLJump(ecl, 0x648c, 0x67d0, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x458, 0x540, 0); // Utilize Spell Practice Jump
            ecl << pair{0x550, 1800}; // Set Health
            ecl << pair{0x570, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x47e4, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST4_MID1:
            ECLJump(ecl, 0x97f8, 0x9ae4, 60);
            break;
        case THPrac::TH14::TH14_ST4_MID2:
            ECLJump(ecl, 0x97f8, 0x9ae4, 60);

            // BossA
            ecl.SetFile(2);
            ecl << pair{0x439, (int8_t)0x32};
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x143c, (int16_t)0 } << pair { 0x1598, (int16_t)0 };
            ecl << pair{0x16c8, 0} << pair{0x16dc, (int16_t)0};

            // BossB
            ecl.SetFile(3);
            ecl << pair{0x542, (int8_t)0x32};
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0xca8, (int16_t)0 } << pair { 0xe04, (int16_t)0 };
            ecl << pair{0xf34, 0} << pair{0xf48, (int16_t)0};
            break;
        case THPrac::TH14::TH14_ST4_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x97f8, 0x9b4c, 60);
            else {
                ECLJump(ecl, 0x97f8, 0x9b74, 60);

                // BossA
                ecl.SetFile(4);
                ECLJump(ecl, 0x9950, 0x9ab4, 0); // Skip Dummy Boss
                ecl << pair{0x3e8, 0}; // Cancel Msg Invi.

                // BossB
                ecl.SetFile(5);
                ECLJump(ecl, 0x4dcc, 0x4f30, 0); // Skip Dummy Boss
                ecl << pair{0x358, 0}; // Cancel Msg Invi.
            }
            break;
        case THPrac::TH14::TH14_ST4_BOSS2:
            ECLJump(ecl, 0x97f8, 0x9b74, 60);

            // BossA
            ecl.SetFile(4);
            ECLJump(ecl, 0x9950, 0x9ab4, 0); // Skip Dummy Boss
            ECLJump(ecl, 0x4e8, 0x5d0, 0); // Utilize Spell Practice Jump
            ecl << pair{0x5e0, 2300}; // Set Health
            ecl << pair{0x600, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x6370, (int16_t)0}; // Disable Item Drops

            // BossB
            ecl.SetFile(5);
            ECLJump(ecl, 0x4dcc, 0x4f30, 0); // Skip Dummy Boss
            ECLJump(ecl, 0x458, 0x540, 0); // Utilize Spell Practice Jump
            ecl << pair{0x550, 2300}; // Set Health
            ecl << pair{0x571, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x1e98, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST4_BOSS3:
            ECLJump(ecl, 0x97f8, 0x9b74, 60);

            // BossA
            ecl.SetFile(4);
            ECLJump(ecl, 0x9950, 0x9ab4, 0); // Skip Dummy Boss
            ecl << pair{0x3e8, 0}; // Cancel Msg Invi.
            ecl << pair{0x804, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x24e4, (int16_t)0 } << pair { 0x2628, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x2718, 59} << pair{0x2794, 0}; // Change Move Time & Wait Time

            // BossB
            ecl.SetFile(5);
            ECLJump(ecl, 0x4dcc, 0x4f30, 0); // Skip Dummy Boss
            ecl << pair{0x358, 0}; // Cancel Msg Invi.
            ecl << pair{0x775, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0xf0c, (int16_t)0 } << pair { 0x1050, (int16_t)0 } << pair { 0x11e4, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x1140, 59} << pair{0x1204, 0} << pair{0x11dc, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST4_BOSS4:
            ECLJump(ecl, 0x97f8, 0x9b74, 60);

            // BossA
            ecl.SetFile(4);
            ECLJump(ecl, 0x9950, 0x9ab4, 0); // Skip Dummy Boss
            ECLJump(ecl, 0x4e8, 0x5d0, 0); // Utilize Spell Practice Jump
            ecl << pair{0x5e0, 2300}; // Set Health
            ecl << pair{0x600, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x6c98, (int16_t)0}; // Disable Item Drops

            // BossB
            ecl.SetFile(5);
            ECLJump(ecl, 0x4dcc, 0x4f30, 0); // Skip Dummy Boss
            ECLJump(ecl, 0x458, 0x540, 0); // Utilize Spell Practice Jump
            ecl << pair{0x550, 2300}; // Set Health
            ecl << pair{0x571, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x2ddc, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST4_BOSS5:
            ECLJump(ecl, 0x97f8, 0x9b74, 60);

            // BossA
            ecl.SetFile(4);
            ECLJump(ecl, 0x9950, 0x9ab4, 0); // Skip Dummy Boss
            ecl << pair{0x3e8, 0}; // Cancel Msg Invi.
            ecl << pair{0x804, (int8_t)0x33}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x44dc, (int16_t)0 } << pair { 0x4634, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x4724, 59} << pair{0x478c, 0}; // Change Move Time & Wait Time

            // BossB
            ecl.SetFile(5);
            ECLJump(ecl, 0x4dcc, 0x4f30, 0); // Skip Dummy Boss
            ecl << pair{0x358, 0}; // Cancel Msg Invi.
            ecl << pair{0x775, (int8_t)0x33}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x1678, (int16_t)0 } << pair { 0x17dc, (int16_t)0 } << pair { 0x1950, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x18cc, 59} << pair{0x1948, 0} << pair{0x1970, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST4_BOSS6:
            ECLJump(ecl, 0x97f8, 0x9b74, 60);

            // BossA
            ecl.SetFile(4);
            ECLJump(ecl, 0x9950, 0x9ab4, 0); // Skip Dummy Boss
            ECLJump(ecl, 0x4e8, 0x5d0, 0); // Utilize Spell Practice Jump
            ecl << pair{0x5e0, 2800}; // Set Health
            ecl << pair{0x600, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x7db4, (int16_t)0}; // Disable Item Drops

            // BossB
            ecl.SetFile(5);
            ECLJump(ecl, 0x4dcc, 0x4f30, 0); // Skip Dummy Boss
            ECLJump(ecl, 0x458, 0x540, 0); // Utilize Spell Practice Jump
            ecl << pair{0x550, 2500}; // Set Health
            ecl << pair{0x571, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x3598, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST5_MID1:
            ECLJump(ecl, 0x8654, 0x8940, 60);
            break;
        case THPrac::TH14::TH14_ST5_MID2:
            ECLJump(ecl, 0x8654, 0x8940, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x3c4, 0x4ac, 0);
            ecl << pair{0xd38, (int16_t)0};
            break;
        case THPrac::TH14::TH14_ST5_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x8654, 0x89bc, 60);
            else
                ECLJump(ecl, 0x8654, 0x89e4, 60);
            break;
        case THPrac::TH14::TH14_ST5_BOSS2:
            ECLJump(ecl, 0x8654, 0x89e4, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x43c, 0x524, 0); // Utilize Spell Practice Jump
            ecl << pair{0x534, 2600}; // Set Health
            ecl << pair{0x554, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x334c, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST5_BOSS3:
            ECLJump(ecl, 0x8654, 0x89e4, 60);
            ecl.SetFile(3);
            ecl << pair{0x83c, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x14b8, (int16_t)0 } << pair { 0x1638, (int16_t)0 } << pair { 0x17ac, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x1728, 59} << pair{0x17cc, 20} << pair{0x17a4, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST5_BOSS4:
            ECLJump(ecl, 0x8654, 0x89e4, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x43c, 0x524, 0); // Utilize Spell Practice Jump
            ecl << pair{0x534, 2100}; // Set Health
            ecl << pair{0x554, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x4350, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST5_BOSS5:
            ECLJump(ecl, 0x8654, 0x89e4, 60);
            ecl.SetFile(3);
            ecl << pair{0x83c, (int8_t)0x33}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x239c, (int16_t)0 } << pair { 0x2530, (int16_t)0 } << pair { 0x26c0, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x2620, 59} << pair{0x26e0, 20} << pair{0x26b8, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST5_BOSS6:
            ECLJump(ecl, 0x8654, 0x89e4, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x43c, 0x524, 0); // Utilize Spell Practice Jump
            ecl << pair{0x534, 5700}; // Set Health
            ecl << pair{0x554, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x59ec, (int16_t)0}; // Disable Item Drops

            ECLJump(ecl, 0x538, 0x265c, 0);
            ECLJump(ecl, 0x2694, 0x59d4, 0);
            break;
        case THPrac::TH14::TH14_ST5_BOSS7:
            ECLJump(ecl, 0x8654, 0x89e4, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x43c, 0x524, 0); // Utilize Spell Practice Jump
            ecl << pair{0x534, 2700}; // Set Health
            ecl << pair{0x554, (int8_t)0x34}; // Set Spell Ordinal

            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x604c, (int16_t)0 } << pair { 0x5f3c, (int16_t)0 } << pair { 0x6168, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x6094, 59} << pair{0x60c8, 0} << pair{0x60b4, 0}; // Change Move Time, Wait Time & Inv. Time
            ecl << pair{0x3b0, (int16_t)0}; // Disable 504
            break;
        case THPrac::TH14::TH14_ST6_MID1:
            ECLJump(ecl, 0x79d0, 0x7bd8, 60);
            break;
        case THPrac::TH14::TH14_ST6_MID2:
            ECLJump(ecl, 0x79d0, 0x7bd8, 60);
            ecl.SetFile(2);
            ecl << pair{0x3d5, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0xda0, (int16_t)0 } << pair { 0xee4, (int16_t)0 } << pair { 0x103c, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0xfd4, 59} << pair{0x105c, 20} << pair{0x1034, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST6_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x7988, 0x7c40, 60);
            else
                st6_boss(2);
            break;
        case THPrac::TH14::TH14_ST6_BOSS2:
            st6_boss(2);
            ECLJump(ecl, 0x540, 0x628, 0); // Utilize Spell Practice Jump
            ecl << pair{0x638, 3000}; // Set Health
            ecl << pair{0x658, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x4ac0, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST6_BOSS3:
            st6_boss(3);
            ecl << pair{0xb3c, (int8_t)0x32}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x166c, (int16_t)0 } << pair { 0x17e0, (int16_t)0 } << pair { 0x1940, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x18d0, 59} << pair{0x1960, 0} << pair{0x1938, 60}; // Change Move Time, Wait Time & Inv. Time
            ecl << pair{0x16c4, (int16_t)0}; // Disable 630
            break;
        case THPrac::TH14::TH14_ST6_BOSS4:
            st6_boss(3);
            ECLJump(ecl, 0x540, 0x628, 0); // Utilize Spell Practice Jump
            ecl << pair{0x638, 2800}; // Set Health
            ecl << pair{0x658, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x58bc, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST6_BOSS5:
            st6_boss(4);
            ecl << pair{0xb3c, (int8_t)0x33}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x27cc, (int16_t)0 } << pair { 0x2924, (int16_t)0 } << pair { 0x2a98, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x2a14, 59} << pair{0x2ab8, 0} << pair{0x2a90, 60}; // Change Move Time, Wait Time & Inv. Time
            ecl << pair{0x2808, (int16_t)0}; // Disable 630
            break;
        case THPrac::TH14::TH14_ST6_BOSS6:
            st6_boss(4);
            ECLJump(ecl, 0x540, 0x7f0, 0); // Utilize Spell Practice Jump
            ecl << pair{0x6928, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST6_BOSS7:
            st6_boss(4);
            ecl << pair{0xb3c, (int8_t)0x34}; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x37f8, (int16_t)0 } << pair { 0x3970, (int16_t)0 } << pair { 0x3ae4, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair{0x3a60, 59} << pair{0x3b04, 0} << pair{0x3adc, 60}; // Change Move Time, Wait Time & Inv. Time
            ecl << pair{0x3834, (int16_t)0}; // Disable 630
            ecl << pair{0x385c, (int16_t)0}; // Disable BossCupEnd
            break;
        case THPrac::TH14::TH14_ST6_BOSS8:
            st6_boss(4);
            ECLJump(ecl, 0x540, 0x628, 0); // Utilize Spell Practice Jump
            ecl << pair{0x638, 1}; // Set Health
            ecl << pair{0x658, (int8_t)0x34}; // Set Spell Ordinal
            ecl << pair{0x75e0, (int16_t)0}; // Disable Item Drops
            if (thPracParam.phase)
            {
                ecl << pair { 0x7CBC, (int16_t)0 };
                ecl << pair { 0x7CE4, (int16_t)0 };
                ecl << pair { 0x7CDC, (float)0.0174533f * thPracParam.st6bs8_phase };

                ecl << pair { 0x7E00, (int16_t)0 };
                ecl << pair { 0x7E28, (int16_t)0 };
                ecl << pair { 0x7E20, (float)-0.0174533f * thPracParam.st6bs8_phase };
            }
            break;
        case THPrac::TH14::TH14_ST6_BOSS9:
            st6_boss(4);

            if (thPracParam.keepSpellDrops) {
                ecl << pair { 0xb3c, (int8_t)0x35 }; // Change Nonspell

            } else {
                ECLJump(ecl, 0x540, 0x628, 0); // Utilize Spell Practice Jump
                ecl << pair { 0x638, 3000 }; // Set Health
                ecl << pair { 0x658, (int8_t)0x35 }; // Set Spell Ordinal
            }
            if (thPracParam.phase == 1) {
                ecl.SetPos(0x8cdc);
                ecl << 30 << 30 << 30 << 30;
            }
            break;
        case THPrac::TH14::TH14_ST6_BOSS10:
            st6_boss(4);
            if (thPracParam.keepSpellDrops) {
                ecl << pair { 0xb3c, (int8_t)0x36 }; // Change Nonspell

            } else {
                ECLJump(ecl, 0x540, 0x628, 0); // Utilize Spell Practice Jump
                ecl << pair { 0x638, 8000 }; // Set Health
                ecl << pair { 0x658, (int8_t)0x36 }; // Set Spell Ordinal
                ECLJump(ecl, 0x63c, 0x4790, 0);
                ECLJump(ecl, 0x47c8, 0x9c18, 0);
            }
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0x638, 6500};
                ecl << pair{0x9fb0, 0};
                ECLJump(ecl, 0xa188, 0xa2cc, 120);
                break;
            case 2:
                ecl << pair{0x638, 3300};
                ecl << pair{0x9fb0, 0};
                ECLJump(ecl, 0xa188, 0xa2cc, 120);
                ECLJump(ecl, 0xa4a8, 0xa5ec, 120);
                break;
            case 3:
                ecl << pair{0x638, 3300};
                ecl << pair{0x9fb0, 0};
                ECLJump(ecl, 0xa188, 0xa2cc, 120);
                ECLJump(ecl, 0xa4a8, 0xa5ec, 120);
                ECLJump(ecl, 0xa7b4, 0xa828, 120);
                break;
            default:
                break;
            }
            break;
        case THPrac::TH14::TH14_ST7_MID1:
            ECLJump(ecl, st7PostMaple, 0x7a64, 60);
            if (!thPracParam.dlg)
                ecl << pair{0x390c, (int16_t)0};
            break;
        case THPrac::TH14::TH14_ST7_MID2:
            ECLJump(ecl, st7PostMaple, 0x7a64, 60);
            ecl << pair{0x390c, (int16_t)0};
            ecl.SetFile(2);

            ECLJump(ecl, 0x528, 0x590, 0); // Disable Effect
            ecl << pair{0x3b4, -32.0f} << pair{0x3b8, 128.0f}; // Change Pos
            ecl << pair{0x801, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0x1efc, (int16_t)0} << pair{0x2028, (int16_t)0}; // Disable SE
            ecl << pair{0x2048, 0} << pair{0x2020, 0}; // Change Wait Time & Inv. Time
            ecl << pair{0x1fe0, (int16_t)0}; // Void 401

            ECLJump(ecl, 0x2d80, 0x2de8, 0); // Disable Effect
            ecl << pair{0x2c0c, 32.0f} << pair{0x2c10, 128.0f}; // Change Pos
            ecl << pair{0x30b5, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0x2260, (int16_t)0}; // Disable SE
            ecl << pair{0x2370, 0} << pair{0x2164, 0}; // Change Wait Time & Inv. Time
            ecl << pair{0x2344, (int16_t)0}; // Void 401
            break;
        case THPrac::TH14::TH14_ST7_MID3:
            ECLJump(ecl, st7PostMaple, 0x7a64, 60);
            ecl << pair{0x390c, (int16_t)0};
            ecl.SetFile(2);

             if (thPracParam.keepSpellDrops) {
                ECLJump(ecl, 0x528, 0x590 - 0x3c, 0); // Disable Effect
                ecl.SetPos(0x590 - 0x3c); // write custom BossItemPhase call for drops
                ecl << 0 << 0x003c000b << 0x04ff0000 << 0
                    << 0x00000010 << 0x73736f42 << 0x6d657449 << 0x73616850
                    << 0x00000065 << 0x00006969 << 0x0000000f << 0x00006969
                    << 0x0000000f << 0x00006669 << 0x00000040;
                ecl << pair { 0x3b4, -32.0f } << pair { 0x3b8, 160.0f }; // Change Pos

            } else {
                ECLJump(ecl, 0x528, 0x590, 0); // Disable Effect
                ecl << pair { 0x3b4, -128.0f } << pair { 0x3b8, 160.0f }; // Change Pos
                ecl << pair { 0x26c0, 0 } << pair { 0x2698, 0 }; // Change Wait Time & Inv. Time
                ecl << pair { 0x2658, (int16_t)0 }; // Void 401
            }
            ecl << pair{0x801, (int8_t)0x33}; // Change Nonspell
            ecl << pair{0x2574, (int16_t)0} << pair{0x26a0, (int16_t)0}; // Disable SE
            if (thPracParam.keepSpellDrops) {
                ECLJump(ecl, 0x2d80, 0x2de8 - 0x3c, 0); // Disable Effect
                ecl.SetPos(0x2de8 - 0x3c); // write custom BossItemPhase call for drops
                ecl << 0 << 0x003c000b << 0x04ff0000 << 0
                    << 0x00000010 << 0x73736f42 << 0x6d657449 << 0x73616850
                    << 0x00000065 << 0x00006969 << 0x0000000f << 0x00006969
                    << 0x0000000f << 0x00006669 << 0x00000040;
                ecl << pair { 0x2c0c, 32.0f } << pair { 0x2c10, 160.0f }; // Change Pos

            } else {
                ECLJump(ecl, 0x2d80, 0x2de8, 0); // Disable Effect
                ecl << pair { 0x2c0c, 128.0f } << pair { 0x2c10, 160.0f }; // Change Pos
                ecl << pair { 0x29e8, 0 } << pair { 0x27dc, 0 }; // Change Wait Time & Inv. Time
                ecl << pair { 0x29bc, (int16_t)0 }; // Void 401
            }
            ecl << pair{0x30b5, (int8_t)0x33}; // Change Nonspell
            ecl << pair{0x28d8, (int16_t)0}; // Disable SE
            break;
        case THPrac::TH14::TH14_ST7_END_NS1:
            if (thPracParam.dlg)
                ECLJump(ecl, st7PostMaple, 0x7b10, 60);
            else
                ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            break;
        case THPrac::TH14::TH14_ST7_END_S1:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 2100 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x31 }; // Set Spell Ordinal
            ecl << pair { 0x691c, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS2:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x32 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x190c, (int16_t)0 } << pair { 0x1ab0, (int16_t)0 } << pair { 0x1c48, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x1ba0, 59 } << pair { 0x1c68, 0 } << pair { 0x1c40, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S2:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 3000 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x32 }; // Set Spell Ordinal
            ecl << pair { 0x9520, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS3:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x33 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x22b4, (int16_t)0 } << pair { 0x2460, (int16_t)0 } << pair { 0x25f8, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x2550, 59 } << pair { 0x2618, 0 } << pair { 0x25f0, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S3:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 2300 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x33 }; // Set Spell Ordinal
            ecl << pair { 0xa670, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS4:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x34 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x2c00, (int16_t)0 } << pair { 0x2da4, (int16_t)0 } << pair { 0x2f3c, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x2e94, 59 } << pair { 0x2f5c, 0 } << pair { 0x2f34, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S4:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 3500 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x34 }; // Set Spell Ordinal
            ecl << pair { 0xae74, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS5:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x35 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x34ec, (int16_t)0 } << pair { 0x3690, (int16_t)0 } << pair { 0x3828, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x3780, 59 } << pair { 0x3848, 0 } << pair { 0x3820, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S5:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 3300 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x35 }; // Set Spell Ordinal
            ecl << pair { 0xb558, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS6:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x36 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x4300, (int16_t)0 } << pair { 0x44ac, (int16_t)0 } << pair { 0x4644, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x459c, 59 } << pair { 0x4664, 0 } << pair { 0x463c, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S6:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 3000 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x36 }; // Set Spell Ordinal
            ecl << pair { 0xc5f0, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS7:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x37 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x4c3c, (int16_t)0 } << pair { 0x4de0, (int16_t)0 } << pair { 0x4f78, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x4ed0, 59 } << pair { 0x4f98, 0 } << pair { 0x4f70, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S7:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 3500 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x37 }; // Set Spell Ordinal
            ecl << pair { 0xd538, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_NS8:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ecl << pair { 0xf08, (int8_t)0x38 }; // Change Nonspell
            if (!thPracParam.keepSpellDrops)
                ecl << pair { 0x5938, (int16_t)0 } << pair { 0x5ae4, (int16_t)0 } << pair { 0x5c7c, (int16_t)0 }; // Disable Item Drops & SE
            ecl << pair { 0x5bd4, 59 } << pair { 0x5c9c, 0 } << pair { 0x5c74, 60 }; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH14::TH14_ST7_END_S8:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair { st7bsSpellHealthVal, 3500 }; // Set Health
            ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x38 }; // Set Spell Ordinal
            ecl << pair { 0xe638, (int16_t)0 }; // Disable Item Drops
            break;
        case THPrac::TH14::TH14_ST7_END_S9:
        {
            constexpr unsigned int st7BossSpell9Duration = 0xf4f8 + 0x10;
            constexpr unsigned int st7BossSpell9BLSAtk1 = 0xf924;
            constexpr unsigned int st7BossSpell9BLSAtk2 = 0xf984;
            constexpr unsigned int st7BossSpell9BLSAtk3 = 0xf9e4;
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            if (thPracParam.keepSpellDrops) {
                ecl << pair { 0xf08, (int8_t)0x39 }; // Change Nonspell

            } else {
                ECLJump(ecl, st7bsPrePushSpellID, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
                ecl << pair { st7bsSpellHealthVal, 4000 }; // Set Health
                ecl << pair { st7bsSpellSubCallOrd, (int8_t)0x39 }; // Set Spell ID in sub call to 9
            }

            switch (thPracParam.phase) {
            case 1:
                ecl << pair { st7BossSpell9Duration, 75 - 22 }; // Adjust duration (skipping 1200f atk 1 + 120f wait)
                ECLJump(ecl, st7BossSpell9BLSAtk1, st7BossSpell9BLSAtk2, 120);
                break;
            case 2:
                ecl << pair { st7BossSpell9Duration, 75 - 44 }; // Adjust duration (idem + 1200f atk2 + 120f wait)
                ECLJump(ecl, st7BossSpell9BLSAtk1, st7BossSpell9BLSAtk3, 120 * 2);
                break;
            default:
                break;
            }
        }
            
            break;
        case THPrac::TH14::TH14_ST7_END_S10:
            ECLJump(ecl, st7PostMaple, st7BossCreateCall, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x790, st7bsPostNotSpellPracCheck, 0); // Utilize Spell Practice Jump
            ecl << pair{st7bsSpellHealthVal, 8000}; // Set Health
            ecl << pair{st7bsSpellHealthVal, (int8_t)0x31} << pair{0x861, (int8_t)0x30}; // Set Spell Ordinal
            ecl << pair{0x6d64, (int16_t)0}; // Disable Item Drops

            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0x840, 6200};
                ECLJump(ecl, 0x70e4, 0x7344, 60);
                break;
            case 2:
                ecl << pair{0x840, 4400};
                ECLJump(ecl, 0x70e4, 0x75b8, 60);
                break;
            case 3:
                ecl << pair{0x840, 2600};
                ECLJump(ecl, 0x70e4, 0x78a0, 60);
                break;
            case 4:
                ecl << pair{0x840, 800};
                ECLJump(ecl, 0x70e4, 0x78a0, 60);
                ECLJump(ecl, 0x78f0, 0x7ba0, 60);
                break;
            default:
                break;
            }
            break;
        default:
            break;
        }
    }
#ifdef THPRAC_PORTABLE
    THPRAC_NOINLINE void THPatchSP(ECLHelper& ecl, uint32_t spell_id)
    {
#else
    THPRAC_NOINLINE void THPatchSP(ECLHelper& ecl)
    {
        uint32_t spell_id = *(int32_t*)(0x4f5844);
#endif
        switch (spell_id) {
        case 100:
        case 101:
        case 102:
        case 103:
            ecl.SetFile(3);
            if (thPracParam.phase == 1) {
                ecl.SetPos(0x8cdc);
                ecl << 30 << 30 << 30 << 30;
            }
            break;
        case 104:
        case 105:
        case 106:
        case 107:
            ecl.SetFile(3);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xae0, 6500};
                ecl << pair{0x9fb0, 0};
                ECLJump(ecl, 0xa188, 0xa2cc, 120);
                break;
            case 2:
                ecl << pair{0xae0, 3300};
                ecl << pair{0x9fb0, 0};
                ECLJump(ecl, 0xa188, 0xa2cc, 120);
                ECLJump(ecl, 0xa4a8, 0xa5ec, 120);
                break;
            case 3:
                ecl << pair{0xae0, 3300};
                ecl << pair{0x9fb0, 0};
                ECLJump(ecl, 0xa188, 0xa2cc, 120);
                ECLJump(ecl, 0xa4a8, 0xa5ec, 120);
                ECLJump(ecl, 0xa7b4, 0xa828, 120);
                break;
            default:
                break;
            }
            break;
        case 119:
            ecl.SetFile(3);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xe94, 6200};
                ECLJump(ecl, 0x70e4, 0x7344, 60);
                break;
            case 2:
                ecl << pair{0xe94, 4400};
                ECLJump(ecl, 0x70e4, 0x75b8, 60);
                break;
            case 3:
                ecl << pair{0xe94, 2600};
                ECLJump(ecl, 0x70e4, 0x78a0, 60);
                break;
            case 4:
                ecl << pair{0xe94, 800};
                ECLJump(ecl, 0x70e4, 0x78a0, 60);
                ECLJump(ecl, 0x78f0, 0x7ba0, 60);
                break;
            default:
                break;
            }
            break;
        default:
            break;
        }
    }
#ifdef THPRAC_PORTABLE
    THPRAC_NOINLINE void THSectionPatch(ECLHelper& ecl)
    {
#else
    THPRAC_NOINLINE void THSectionPatch()
    {
        ECLHelper ecl;
        ecl.SetBaseAddr((void*)GetMemAddr(0x4db544, 0xcc, 0xC));
#endif

        auto section = thPracParam.section;
        if (section >= 10000 && section < 20000) {
            int stage = (section - 10000) / 100;
            int portionId = (section - 10000) % 100;
            THStageWarp(ecl, stage, portionId);
        } else {
            THPatch(ecl, (th_sections_t)section);
        }
    }

    int THBGMTest()
    {
        if (!thPracParam.mode)
            return 0;
        else if (unsigned(thPracParam.section) >= std::size(th_sections_bgm))
            return 0;
        else if (thPracParam.dlg)
            return 0;
        else
            return th_sections_bgm[thPracParam.section];
    }
#ifdef THPRAC_PORTABLE
    bool THSaveReplay(std::vector<uint8_t>& bytes, size_t limit)
    {
        return ReplaySaveParam(bytes, thPracParam.GetJson(), limit);
    }
#else
    void THSaveReplay(char* repName)
    {
        ReplaySaveParam(mb_to_utf16(repName, 932).c_str(), thPracParam.GetJson());
    }
#endif

#ifndef THPRAC_PORTABLE
    static void RenderLockTimer(ImDrawList* p)
    {
        if (g_lock_timer_flag) {
            g_lock_timer++;
            g_lock_timer_flag = false;
        }

        if (g_adv_igi_options.enable_lock_timer_autoly && *THOverlay::singleton().mTimeLock) {
            std::string time_text = std::format("{:.2f}", (float)g_lock_timer / 60.0f);
            auto sz = ImGui::CalcTextSize(time_text.c_str());
            p->AddRectFilled({ 64.0f, 0.0f }, { 220.0f, sz.y }, 0xFFFFFFFF);
            p->AddText({ 220.0f - sz.x, 0.0f }, 0xFF000000, time_text.c_str());
        }
    }

    void RenderBtHitbox(ImDrawList* p)
    {
        // show bullet hitbox
        if (g_show_bullet_hitbox) {
            DWORD ppl = *(DWORD*)0x4DB67C;
            if ((thPracParam.mode == 1 || THGuiRep::singleton().mRepStatus) && ppl) {
                ImGuiIO& io = ImGui::GetIO();
                float x_ratio = io.DisplaySize.x / 1280.0f;
                float y_ratio = io.DisplaySize.y / 960.0f;
                p->PushClipRect({ 64.0f * x_ratio, 32.0f * y_ratio }, { 832.0f * x_ratio, 928.0f * y_ratio });
                auto Multiply = [](ImVec2 a, ImVec2 b) -> ImVec2 {
                    return { a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x };
                };
                auto Add = [](ImVec2 a, ImVec2 b) -> ImVec2 {
                    return { a.x + b.x, a.y + b.y };
                };
                auto GetClientFromStage = [&](ImVec2 stage) -> ImVec2 {
                    float x = stage.x;
                    float y = stage.y;

                    y = y * 2.0f + 32.0f;
                    x = x * 2.0f + 448.0f;
                    return { x * x_ratio, y * y_ratio };
                };

                // bts
                DWORD psht = *(DWORD*)(ppl + 0x688);
                if (psht) {
                    float plhit = *(float*)(*(DWORD*)(ppl + 0x688) + 4);
                    if ((*(BYTE*)(*(DWORD*)(0x4DB67C) + 0x182D4) & 0x10) != 0) // bigger
                        plhit = (float)(*(float*)(*(DWORD*)(0x4DB67C) + 0x18308) * 3.5999999) * plhit;
                    DWORD pbtx = *(DWORD*)(0x4DB530);
                    if (pbtx) {
                        DWORD iter = *(DWORD*)(pbtx + 0x80);
                        while (iter) {
                            DWORD pbt = *(DWORD*)(iter);
                            ImVec2 pos = *(ImVec2*)(pbt + 0xBC0);
				            DWORD v3 = *(DWORD*)(pbt + 0x20);
                            if ((v3 & 2) != 0) {
                                if ((v3 & 0x40) != 0) {
                                    if ((v3 & 0x10) == 0) {
                                        //rc
                                    } else {
                                        float radius = *(float*)(pbt + 0x13BC) * *(float*)(pbt + 0xBE0);
                                        float bt_hit2 = sqrt(radius * radius + plhit * plhit);
                                        auto pos2 = GetClientFromStage(pos);
                                        p->AddCircleFilled(pos2, bt_hit2 * x_ratio*2.0f, 0x6622DDCC); // AGBR
                                        p->AddCircle(pos2, bt_hit2 * x_ratio * 2.0f, 0xCCFF00FF); // AGBR
                                        iter = *(DWORD*)(iter + 4);
                                    }
                                } else if ((v3 & 0x10) != 0) {
                                    float radius = *(float*)(pbt + 0xBE0);
                                    float bt_hit2 = sqrt(radius * radius + plhit * plhit);
                                    auto pos2 = GetClientFromStage(pos);
                                    p->AddCircleFilled(pos2, bt_hit2 * x_ratio * 2.0f, 0x6622DDCC); // AGBR
                                    p->AddCircle(pos2, bt_hit2 * x_ratio * 2.0f, 0xCCFF00FF); // AGBR
                                    iter = *(DWORD*)(iter + 4);
                                } else {
                                    //rc
                                }
                            }

                        }
                    }
                }

                // atts
                DWORD p_arr = ppl + 0xDE18;
                for (int i = 0; i < 256; i++)
                {
                    DWORD p_att = p_arr + 0xA4 * i;
                    DWORD flag = *(DWORD*)(p_att + 0x10);
                    if (flag & 1)
                    {
                        if (flag & 2)
                        {//circle
                            float radius = *(float*)(p_att + 0x14);
                            ImVec2 pos = *(ImVec2*)(p_att + 0x2C);
                            auto pos2 = GetClientFromStage(pos);
                            p->AddCircleFilled(pos2, radius * x_ratio * 2.0f, 0x5522DD55); // AGBR
                            p->AddCircle(pos2, radius * x_ratio * 2.0f, 0xCCFFFFFF);
                        }
                        else
                        {//rect
                            float width = *(float*)(p_att + 0x24);
                            float height = *(float*)(p_att + 0x28);
                            float angle = *(float*)(p_att + 0x1C);
                            ImVec2 pos = *(ImVec2*)(p_att + 0x2C);

                            ImVec2 posA = { width * 0.5f, -height * 0.5f };
                            ImVec2 posB = { width * 0.5f, height * 0.5f };
                            ImVec2 posC = { -width * 0.5f, -height * 0.5f };
                            ImVec2 posD = { -width * 0.5f, height * 0.5f };
                            ImVec2 rotation = { cosf(angle), sinf(angle) };
                            posA = Multiply(posA, rotation);
                            posB = Multiply(posB, rotation);
                            posC = Multiply(posC, rotation);
                            posD = Multiply(posD, rotation);
                            posA = GetClientFromStage(Add(posA, pos));
                            posB = GetClientFromStage(Add(posB, pos));
                            posC = GetClientFromStage(Add(posC, pos));
                            posD = GetClientFromStage(Add(posD, pos));
                            p->AddQuadFilled(posA, posB, posD, posC, 0x5522DD55);
                            p->AddQuad(posA, posB, posD, posC, 0xCCFFFFFF);
                        }
                    }
                }

                //enms
                DWORD enmBase = *(DWORD*)(0x4DB544);
                if (enmBase) {
                    DWORD iter = *(DWORD*)(enmBase + 0xD0);
                    while (iter) {
                        DWORD pEnm = *(DWORD*)(iter);
                        {
                            //+4054
                            DWORD flag = *(DWORD*)(pEnm + 0x11f0 + 0x4054);
                            ImVec2 pos = *(ImVec2*)(pEnm + 0x11f0 + 0x44);
                            if (*(DWORD*)(pEnm + 0x11f0 + 0x4114) == 0x42C9C0)
                            //cup
                            {
                                DWORD anm = *(DWORD*)(pEnm + 0x11f0 + 0x128);
                                DWORD pTex = asm_call<0x47F0A0, Thiscall, DWORD>(*(DWORD*)0x4F56CC, anm);
                                if (pTex)
                                {
                                    ImVec2 sz = *(ImVec2*)(pTex + 0x60);
                                    float angle = *(float*)(pTex + 0x50);

                                    sz.x *= 32.0f;
                                    sz.y *= 192.0f;

                                    ImVec2 pos2 = { pos.x, pos.y + 24.0f };
                                    ImVec2 p1 {- sz.y * 0.5f, - sz.x * 0.5f };
                                    ImVec2 p2 {+ sz.y * 0.5f, - sz.x * 0.5f };
                                    ImVec2 p3 {+ sz.y * 0.5f, + sz.x * 0.5f };
                                    ImVec2 p4 {- sz.y * 0.5f, + sz.x * 0.5f };

                                    ImVec2 A { cosf(angle), sinf(angle) };
                                    p1 = GetClientFromStage(Add(Multiply(p1, A), pos2));
                                    p2 = GetClientFromStage(Add(Multiply(p2, A), pos2));
                                    p3 = GetClientFromStage(Add(Multiply(p3, A), pos2));
                                    p4 = GetClientFromStage(Add(Multiply(p4, A), pos2));

                                    p->AddQuad(p1, p2, p3, p4, 0xFF00FF00);
                                    p->AddQuadFilled(p1, p2, p3, p4, 0x44FF00FF);

                                    pos2 = { pos2.x, pos2.y + 32.0f };
                                    float radius = 48.0f;
                                    p->AddCircle(GetClientFromStage(pos2), radius * x_ratio * 2.0f, 0xFF00FF00);
                                    p->AddCircleFilled(GetClientFromStage(pos2), radius * x_ratio * 2.0f, 0x44FF00FF);

                                }
                            }
                            if ((flag & 0x20) == 0)
                            {
                                if ((flag & 0x1000)){
                                    // rc
                                    ImVec2 hit = *(ImVec2*)(pEnm + 0x11f0 + 0x110);// bei dan
                                    ImVec2 att = *(ImVec2*)(pEnm + 0x11f0 + 0x118);// ti shu
                                    float angle = *(float*)(pEnm + 0x11f0 + 0x120);

                                    ImVec2 p1 { - att.y * 0.5f, - att.x * 0.5f };
                                    ImVec2 p2 { + att.y * 0.5f, - att.x * 0.5f };
                                    ImVec2 p3 { + att.y * 0.5f, + att.x * 0.5f };
                                    ImVec2 p4 { - att.y * 0.5f, + att.x * 0.5f };
                                    ImVec2 A { cosf(angle), sinf(angle) };
                                    p1 = GetClientFromStage(Add(Multiply(p1, A),pos));
                                    p2 = GetClientFromStage(Add(Multiply(p2, A),pos));
                                    p3 = GetClientFromStage(Add(Multiply(p3, A),pos));
                                    p4 = GetClientFromStage(Add(Multiply(p4, A),pos));
                                    if ((flag & 0x2) == 0) {
                                        p->AddQuad(p1, p2, p3, p4, 0xFF00FF00);
                                        p->AddQuadFilled(p1, p2, p3, p4, 0x44FF00FF);
                                    }
                                    p1 = { - hit.y * 0.5f, - hit.x * 0.5f };
                                    p2 = { + hit.y * 0.5f, - hit.x * 0.5f };
                                    p3 = { + hit.y * 0.5f, + hit.x * 0.5f };
                                    p4 = { - hit.y * 0.5f, + hit.x * 0.5f };
                                    p1 = GetClientFromStage(Add(Multiply(p1, A), pos));
                                    p2 = GetClientFromStage(Add(Multiply(p2, A), pos));
                                    p3 = GetClientFromStage(Add(Multiply(p3, A), pos));
                                    p4 = GetClientFromStage(Add(Multiply(p4, A), pos));
                                    if ((flag & 0x1) == 0) {
                                        p->AddQuad(p1, p2, p3, p4, 0xFFFF00FF);
                                        p->AddQuadFilled(p1, p2, p3, p4, 0x44FF00FF);
                                    }
                                }
                                else
                                {
                                    float radius = *(float*)(pEnm + 0x11f0 + 0x110)*0.5f;
                                    float radius2 = *(float*)(pEnm + 0x11f0 + 0x118) * 0.5f;
                                    if ((flag & 0x1) == 0) {
                                        p->AddCircle(GetClientFromStage(pos), radius * x_ratio * 2.0f, 0xFF00FF00);
                                        p->AddCircleFilled(GetClientFromStage(pos), radius * x_ratio * 2.0f, 0x4400FF00);
                                    }
                                    if ((flag & 0x2) == 0) {
                                        p->AddCircle(GetClientFromStage(pos), radius2 * x_ratio * 2.0f, 0xFFFF00FF);
                                        p->AddCircleFilled(GetClientFromStage(pos), radius2 * x_ratio * 2.0f, 0x44FF00FF);
                                    }
                                }
                            }
                        }
                        iter = *(DWORD*)(iter + 0x4);
                    }
                }

                p->PopClipRect();
            }
        }
    }

#pragma warning(push)
#pragma warning(disable : 4456)
    void RenderHitBar(ImDrawList* p)
    {
        int items = *(DWORD*)(0x4F5880);
        bool border = true;
        if (items == 0) {
            border = false;
            DWORD pitems = *(DWORD*)(0x4DB660);
            if (pitems) {
                DWORD iter = pitems + 0x14;
                for (int i = 0; i < 0x1258; i++) {
                    int type = *(DWORD*)(iter + 0xBF4);
                    int movement = *(DWORD*)(iter + 0xBF0);
                    if (movement != 0)
                        if (type == 1 || type == 2 || type == 3)
                            items++;
                    iter += 0xC18;
                }
            }
        }
        DWORD ppl = *(DWORD*)(0x004DB67C);
        if (ppl) {
            float num = 0.0f;
            DWORD col = 0xFFFFFFFF;
            DWORD col2 = 0xFF000000;
            if (items < 20) {
                num = items / 20.0f;
                col = 0xFF888888;
            } else if (items < 30) {
                num = (items - 20.0f) / 10.0f;
                col = 0xFF0000FF;
                col2 = 0xFF888888;
            } else if (items < 40) {
                num = (items - 30.0f) / 10.0f;
                col = 0xFF00FFCC;
                col2 = 0xFF0000FF;
            } else if (items < 50) {
                num = (items - 40.0f) / 10.0f;
                col = 0xFF00FF00;
                col2 = 0xFF00FFCC;
            } else if (items < 60) {
                num = (items - 50.0f) / 10.0f;
                col = 0xFFFFCC00;
                col2 = 0xFF00FF00;
            } else {
                num = 1.0f;
                col = 0xFFFFFF00;
                col2 = 0xFFFFCC00;
            }
            ImGuiIO& io = ImGui::GetIO();
            float x_ratio = io.DisplaySize.x / 1280.0f;
            float y_ratio = io.DisplaySize.y / 960.0f;

            float xpos = *(float*)(ppl + 0x5B0) * 2.0f * x_ratio + 448.0f * x_ratio;
            float ypos = *(float*)(ppl + 0x5B4) * 2.0f * y_ratio + 32.0f * y_ratio;
            p->PushClipRect({ 64.0f * x_ratio, 32.0f * y_ratio }, { 832.0f * x_ratio, 928.0f * y_ratio });
            const float bar_xszhalf = 48.0f * x_ratio;
            const float bar_yszhalf = 4.0f * y_ratio;
            const float bar_yofs = 48.0f * y_ratio;
            // st5 rev
            float stage_y_rev = 1.0f, stage_x_rev = 1.0f, stage_rotate = 0.0f;
            if (*(DWORD*)0x4D9128) {
                stage_y_rev = *(float*)((*(DWORD*)0x4D9128) + 0x64);
                stage_x_rev = *(float*)((*(DWORD*)0x4D9128) + 0x60);
                stage_rotate = *(float*)((*(DWORD*)0x4D9128) + 0x50);
            }
            auto GetXY_Revd = [stage_y_rev, stage_x_rev, stage_rotate, y_ratio, x_ratio](ImVec2 pos) -> ImVec2 {
                float &x = pos.x, &y = pos.y;
                float dx = x - 448.0f * x_ratio, dy = y - 480.0f * y_ratio;
                if (stage_rotate != 0.0f) {

                    float c = cosf(stage_rotate);
                    float s = sinf(stage_rotate);
                    float a = dx * c - dy * s;
                    float b = dx * s + dy * c;
                    dx = a;
                    dy = b;
                }
                dx *= stage_x_rev;
                dy *= stage_y_rev;
                return { dx + 448.0f * x_ratio, dy + 480.0f * y_ratio };
            };
            auto AddQuadFilled_Revd = [stage_y_rev, stage_x_rev, stage_rotate, y_ratio, x_ratio, p, GetXY_Revd](ImVec2 pmin, ImVec2 pmax, DWORD col) -> void {
                ImVec2 p3 = { pmax.x, pmin.y }, p4 = { pmin.x, pmax.y };
                p->AddQuadFilled(GetXY_Revd(pmin), GetXY_Revd(p3), GetXY_Revd(pmax), GetXY_Revd(p4), col);
            };
            auto AddQuad_Revd = [stage_y_rev, stage_x_rev, stage_rotate, y_ratio, x_ratio, p, GetXY_Revd](ImVec2 pmin, ImVec2 pmax, DWORD col) -> void {
                ImVec2 p3 = { pmax.x, pmin.y }, p4 = { pmin.x, pmax.y };
                p->AddQuad(GetXY_Revd(pmin), GetXY_Revd(p3), GetXY_Revd(pmax), GetXY_Revd(p4), col);
            };
            // shadow
            {
                ImVec2 pmin, pmax;
                if (items >= 20) {
                    pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    pmax = { pmin.x + bar_xszhalf * 2.0f, pmin.y + bar_yszhalf * 2.0f };
                } else {
                    pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    pmax = { pmin.x + bar_xszhalf * 2.0f * num, pmin.y + bar_yszhalf * 2.0f };
                }
                pmin.x += 1.0f;
                pmin.y += 1.0f;
                pmax.x += 1.0f;
                pmax.y += 1.0f;
                AddQuadFilled_Revd(pmin, pmax, col2);
            }
            {
                ImVec2 pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                ImVec2 pmax = { pmin.x + bar_xszhalf * 2.0f * num, pmin.y + bar_yszhalf * 2.0f };
                AddQuadFilled_Revd(pmin, pmax, col);
                if (border) {
                    ImVec2 pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    ImVec2 pmax = { pmin.x + bar_xszhalf * 2.0f, pmin.y + bar_yszhalf * 2.0f };
                    AddQuad_Revd(pmin, pmax, 0xFFFFFF00);
                } else {
                    ImVec2 pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    ImVec2 pmax = { pmin.x + bar_xszhalf * 2.0f, pmin.y + bar_yszhalf * 2.0f };
                    AddQuad_Revd(pmin, pmax, 0xFFCCCCCC);
                }
            }
            p->PopClipRect();
        }
    }
#pragma warning(pop)

    HOOKSET_DEFINE(THMainHook)
    EHOOK_DY(th14_inf_lives, 0x0044F617,1,
    {
        if ((*(THOverlay::singleton().mInfLives))) {
            if (!g_adv_igi_options.map_inf_life_to_no_continue) {
                pCtx->Eax++;
            } else {
                if (*(DWORD*)(0x4F5864) == 0)
                    pCtx->Eax++;
            }
        }
    })
    EHOOK_DY(th14_everlasting_bgm, 0x46ef90, 1, {
        int32_t retn_addr = ((int32_t*)pCtx->Esp)[0];
        int32_t bgm_cmd = ((int32_t*)pCtx->Esp)[1];
        int32_t bgm_id = ((int32_t*)pCtx->Esp)[2];
        // 4th stack item = i32 call_addr

        bool el_switch;
        bool is_practice;
        bool result;

        el_switch = *(THOverlay::singleton().mElBgm) && !THGuiRep::singleton().mRepStatus && thPracParam.mode == 1 && thPracParam.section;
        is_practice = (*((int32_t*)0x4f58b8) & 0x1); // is restarting
        result = ElBgmTest<0x445743, 0x436526, 0x448e91, 0x44908a, 0xffffffff>(
            el_switch, is_practice, retn_addr, bgm_cmd, bgm_id, 0xffffffff);

        if (result) {
            pCtx->Eip = 0x46f022;
        }
    })
    EHOOK_DY(th14_param_reset, 0x45a111, 7, {
        thPracParam.Reset();
        THAdvOptWnd::singleton().ToggleLock(false);
    })
    EHOOK_DY(th14_prac_menu_1, 0x45e768, 7, {
        THGuiPrac::singleton().State(1);
        THAdvOptWnd::singleton().ToggleLock(false);
    })
    EHOOK_DY(th14_prac_menu_2, 0x45e787, 3, {
        THGuiPrac::singleton().State(2);
    })
    EHOOK_DY(th14_prac_menu_3, 0x45ea9f, 7, {
        THGuiPrac::singleton().State(3);
        THAdvOptWnd::singleton().ToggleLock(true);
    })
    EHOOK_DY(th14_prac_menu_4, 0x45eb40, 7, {
        THGuiPrac::singleton().State(4);
    })
    PATCH_DY(th14_prac_menu_enter_1, 0x45e847, "eb")
    EHOOK_DY(th14_prac_menu_enter_2, 0x45eafc, 1, {
        pCtx->Ecx = thPracParam.stage;
    })
    PATCH_DY(th14_disable_prac_menu_1, 0x45eca7, "eb3b")
    EHOOK_DY(th14_menu_rank_fix, 0x449c3d, 5, {
        *((int32_t*)0x4f5844) = -1;
        *((int32_t*)0x4f5834) = *((int32_t*)0x4d5984);
    })
    EHOOK_DY(th14_fake_type, 0x0042ABAF,3,
    {
        if (thPracParam.mode == 1 && thPracParam.faketype != 0 && thPracParam.stage == 3) {
            pCtx->Eax = thPracParam.faketype == 1?0:1;
        }
    })
    EHOOK_DY(th14_patch_main, 0x4360ce, 1, {
        if (thPracParam.mode == 1) {
            *(int32_t*)(0x4f5830) = (int32_t)(thPracParam.score / 10);
            *(int32_t*)(0x4f5864) = thPracParam.life;
            *(int32_t*)(0x4f5868) = thPracParam.life_fragment;
            *(int32_t*)(0x4f5870) = thPracParam.bomb;
            *(int32_t*)(0x4f5874) = thPracParam.bomb_fragment;
            *(int32_t*)(0x4f5894) = thPracParam.cycle;
            *(int32_t*)(0x4f5858) = thPracParam.power;
            *(int32_t*)(0x4f584c) = thPracParam.value * 100;
            *(int32_t*)(0x4f5840) = thPracParam.graze; // 0x4E7420: Chapter Graze

            THSectionPatch();
        } else if (thPracParam.mode == 2) {
            ECLHelper ecl;
            ecl.SetBaseAddr((void*)GetMemAddr(0x4db544, 0xcc, 0xC));
            THPatchSP(ecl);
        }
        thPracParam._playLock = true;
    })
    EHOOK_DY(th14_bgm, 0x43699a, 2, {
        if (THBGMTest()) {
            PushHelper32(pCtx, 1);
            pCtx->Eip = 0x43699c;
        }
    }) EHOOK_DY(th14_on_restart, 0x447810, 5, {
        THAdvOptWnd::singleton().ToggleLock(true);
    })
    EHOOK_DY(th14_normal_game_enter, 0x45e63e, 8, {
        THAdvOptWnd::singleton().ToggleLock(true);
    }) EHOOK_DY(th14_rep_save, 0x455bf2, 5, {
        char* repName = (char*)(pCtx->Esp + 0x38);
        if (thPracParam.mode == 1)
            THSaveReplay(repName);
        else if (thPracParam.mode == 2 && thPracParam.phase)
            THSaveReplay(repName);
        THAdvOptWnd::singleton().SaveReplay(mb_to_utf16(repName, 932).c_str());
    }) EHOOK_DY(th14_rep_menu_1, 0x45f10b, 3, {
        THGuiRep::singleton().State(1);
        THAdvOptWnd::singleton().ToggleLock(false);
        THAdvOptWnd::singleton().DeselectReplay();
    }) EHOOK_DY(th14_rep_menu_2, 0x45f216, 5, {
        THGuiRep::singleton().State(2);
        THAdvOptWnd::singleton().SelectReplay();
    }) EHOOK_DY(th14_rep_menu_3, 0x45f3ed, 2, {
        THGuiRep::singleton().State(3);
        THAdvOptWnd::singleton().ToggleLock(true);
    })
    EHOOK_DY(th14_sp_menu_1, 0x464068, 3, {
        if (THGuiSP::singleton().State()) {
            THAdvOptWnd::singleton().ToggleLock(true);
        } else {
            pCtx->Eip = 0x46409f;
        }
    })
    EHOOK_DY(th14_sp_menu_2, 0x463fd8, 6, {
        THAdvOptWnd::singleton().ToggleLock(false);
        if (THGuiSP::singleton().mState) {
            pCtx->Eip = 0x464068;
        }
    })
    EHOOK_DY(th14_update, 0x40138a, 1, {
        GameGuiBegin(IMPL_WIN32_DX9, !THAdvOptWnd::singleton().IsOpen());

        // Gui components update
        THGuiPrac::singleton().Update();
        THGuiRep::singleton().Update();
        THOverlay::singleton().Update();
        THGuiSP::singleton().Update();
        TH14InGameInfo::singleton().Update();

        auto p = ImGui::GetOverlayDrawList();

        RenderBtHitbox(p);
        // in case boss movedown do not disabled when playing normal games
        {
            if (THAdvOptWnd::singleton().forceBossMoveDown) {
                auto sz = ImGui::CalcTextSize(S(TH_BOSS_FORCE_MOVE_DOWN));
                p->AddRectFilled({ 240.0f, 0.0f }, { sz.x + 240.0f, sz.y }, 0xFFCCCCCC);
                p->AddText({ 240.0f, 0.0f }, 0xFFFF0000, S(TH_BOSS_FORCE_MOVE_DOWN));
            }
        }

        // hit bar

        if (g_adv_igi_options.th14_showDropBar)
            RenderHitBar(p);

        if (g_adv_igi_options.show_keyboard_monitor && GetMemContent(PLAYER_PTR))
            KeysHUD(14, { 1280.0f, 0.0f }, { 840.0f, 0.0f }, g_adv_igi_options.keyboard_style);

        RenderLockTimer(p);
        GameUpdateOuter(p, 14);

        bool drawCursor = THAdvOptWnd::StaticUpdate() || THGuiPrac::singleton().IsOpen() || THGuiSP::singleton().IsOpen();
        GameGuiEnd(drawCursor);
    })
    EHOOK_DY(th14_player_state, 0x44DBD0,1,
    {
        if (g_adv_igi_options.show_keyboard_monitor)
            RecordKey(14, *(DWORD*)(0x004D6A90));
    }) 
    EHOOK_DY(th14_render, 0x40149a, 1, {
        GameGuiRender(IMPL_WIN32_DX9);
    })
    HOOKSET_ENDDEF()

    HOOKSET_DEFINE(THInGameInfo)
    EHOOK_DY(th14_game_start, 0x4375BE,7, // gamestart-bomb set
    {
        TH14InGameInfo::singleton().mBombCount = 0;
        TH14InGameInfo::singleton().mMissCount = 0;
        TH14InGameInfo::singleton().m05Count = 0;
        TH14InGameInfo::singleton().m08Count = 0;
        TH14InGameInfo::singleton().m12Count = 0;
        TH14InGameInfo::singleton().m16Count = 0;
        TH14InGameInfo::singleton().m20Count = 0;
    })
    EHOOK_DY(th14_bomb_dec, 0x41218A,5, // bomb dec
    {
        TH14InGameInfo::singleton().mBombCount++;
    })
    EHOOK_DY(th14_life_dec, 0x44F618,5, // life dec
    {
        TH14InGameInfo::singleton().mMissCount++;
        FastRetry(thPracParam.mode);
    })
    EHOOK_DY(th14_get_item, 0x438DF8,6,
    {
        int item_cnt = *(int32_t*)(0x4F5880);
        if (item_cnt >= 60)
            TH14InGameInfo::singleton().m20Count++;
        else if (item_cnt >= 50)
            TH14InGameInfo::singleton().m16Count++;
        else if (item_cnt >= 40)
            TH14InGameInfo::singleton().m12Count++;
        else if (item_cnt >= 30)
            TH14InGameInfo::singleton().m08Count++;
        else if (item_cnt >= 20)
            TH14InGameInfo::singleton().m05Count++;
    })
    EHOOK_DY(th14_lock_timer1, 0x42EC6B,10, // initialize
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th14_lock_timer2, 0x4288B6,4, // spell case 522/528/537/538/539
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th14_lock_timer3, 0x4289EA,5, // spellEnd case 523
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th14_lock_timer4, 0x427888,2, // set boss mode case 512
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th14_lock_timer5, 0x42C0D4,6, // decrease time (update)
    {
        g_lock_timer_flag = true;
    })
    HOOKSET_ENDDEF() 
    static __declspec(noinline) void THGuiCreate()
    {
        if (ImGui::GetCurrentContext()) {
            return;
        }
        // Init
        GameGuiInit(IMPL_WIN32_DX9, 0x4d8f68, WINDOW_PTR,
            Gui::INGAGME_INPUT_GEN2, 0x4d6884, 0x4d6880, 0,
            (*((int32_t*)0x4f7a54) >> 2) & 0xf);

        SetDpadHook(0x401A8E, 3);
        // Gui components creation
        THGuiPrac::singleton();
        THGuiRep::singleton();
        THOverlay::singleton();
        THGuiSP::singleton();
        TH14InGameInfo::singleton();

        // Hooks
        EnableAllHooks(THMainHook);
        EnableAllHooks(THInGameInfo);

        // Reset thPracParam
        thPracParam.Reset();
    }
    HOOKSET_DEFINE(THInitHook)
    PATCH_DY(th14_disable_demo, 0x45996c, "ffffff7f")
    PATCH_DY(th14_disable_mutex, 0x469387, "90e9")
    PATCH_DY(th14_startup_1, 0x4595a5, "eb")
    PATCH_DY(th14_startup_2, 0x45a173, "eb")
    EHOOK_DY(th14_gui_init_1, 0x45a591, 3, {
        self->Disable();
        THGuiCreate();
    })
    EHOOK_DY(th14_gui_init_2, 0x46b37b, 1, {
        self->Disable();
        THGuiCreate();
    })
    HOOKSET_ENDDEF()
}

void TH14Init()
{
    EnableAllHooks(TH14::THInitHook);
    InitHook(14,(void*)0x46b4b3, (void*)0x46b2de);
}
#else
    static void RenderLockTimer(ImDrawList* p)
    {
        if (g_lock_timer_flag) {
            g_lock_timer++;
            g_lock_timer_flag = false;
        }

        if (g_adv_igi_options.enable_lock_timer_autoly && *THOverlay::singleton().mTimeLock) {
            std::string time_text = std::format("{:.2f}", (float)g_lock_timer / 60.0f);
            auto sz = ImGui::CalcTextSize(time_text.c_str());
            p->AddRectFilled({ 64.0f, 0.0f }, { 220.0f, sz.y }, 0xFFFFFFFF);
            p->AddText({ 220.0f - sz.x, 0.0f }, 0xFF000000, time_text.c_str());
        }
    }

    static bool THGuiCreate()
    {
        if (g_gameGuiContext) return true;
        InitHook(14);
        auto* saved = ImGui::GetCurrentContext();
        if (!GameGuiInit(Gui::INGAGME_INPUT_GEN2, reinterpret_cast<intptr_t>(&pressedKeys),
                         reinterpret_cast<intptr_t>(&repeatedKeys))) {
            ReleaseCursor();
            ImGui::DestroyContext(g_gameGuiContext);
            g_gameGuiContext = nullptr;
            ImGui::SetCurrentContext(saved);
            SDL_Log("Cannot initialize TH14 practice fonts or renderer");
            return false;
        }
        if (Sdl::locale >= 0) Gui::LocaleSet(static_cast<Gui::locale_t>(Sdl::locale));
        Gui::MenuChordInitArrays();
        THGuiPrac::singleton();
        THGuiRep::singleton();
        THGuiSP::singleton();
        THOverlay::singleton();
        TH14InGameInfo::singleton();
        THAdvOptWnd::singleton();
        if (saved) ImGui::SetCurrentContext(saved);
        return true;
    }



    void RenderBtHitbox(ImDrawList* p)
    {
        if (!g_show_bullet_hitbox || !Playing() || (thPracParam.mode != 1 && !THGuiRep::singleton().mRepStatus)) return;
        auto& battle = *game->battle;
        const auto& copy = game->compositor.copies[0];
        const float scale = ImGui::GetIO().DisplaySize.x / 640.f;
        auto point = [&](th11::Vec3 pos) {
            const auto x = pos.x, y = pos.y - 224.f;
            const float c = std::cos(copy.rotation.z), s = std::sin(copy.rotation.z);
            return ImVec2((224 + (x*c - y*s)*copy.scale.x)*scale, (240 + (x*s + y*c)*copy.scale.y)*scale);
        };
        p->PushClipRect({32*scale,16*scale},{416*scale,464*scale});
        for (auto* bullet = battle.bullets.first_th14(); bullet; bullet = bullet->th14_active_next) {
            if (!(bullet->flags & 2) || (bullet->flags & 16)) continue;
            auto pos = point(bullet->position);
            float r = bullet->hitbox.x * bullet->th14_size * scale;
            p->AddCircleFilled(pos, r, 0x6622DDCC);
            p->AddCircle(pos, r, 0xCCFF00FF);
        }
        for (const auto& area : battle.player->shots.th14_areas) {
            if (!(area.flags & 1)) continue;
            if (area.flags & 2) {
                auto pos = point(area.position);
                p->AddCircleFilled(pos, area.radius * scale, 0x5522DD55);
                p->AddCircle(pos, area.radius * scale, 0xCCFFFFFF);
            } else {
                auto corner = [&](float x, float y) {
                    auto pos = area.position;
                    const float c = std::cos(area.angle), s = std::sin(area.angle);
                    pos.x += area.size.x*x*c - area.size.y*y*s;
                    pos.y += area.size.x*x*s + area.size.y*y*c;
                    return point(pos);
                };
                const auto a = corner(-.5f,-.5f), b = corner(.5f,-.5f);
                const auto c = corner(.5f,.5f), d = corner(-.5f,.5f);
                p->AddQuadFilled(a,b,c,d,0x5522DD55);
                p->AddQuad(a,b,c,d,0xCCFFFFFF);
            }
        }
        for (const auto& [enemy, entry] : battle.enemies.entries) {
            const auto& e = enemy->state;
            if ((e.flags & 0x21) || e.hitbox.x <= 0) continue;
            auto center = point(e.current.position);
            float r = e.hitbox.x * scale * .5f;
            p->AddCircle(center,r,0xFF00FF00);
            p->AddCircleFilled(center,r,0x4400FF00);
        }
        p->PopClipRect();
    }

    void RenderHitBar(ImDrawList* p)
    {
        if (!Playing()) return;
        int items = game->economy.th14_combo.count;
        bool border = items != 0;
        if (!items) items = ItemCount();
        {
            float num = 0.0f;
            uint32_t col = 0xFFFFFFFF;
            uint32_t col2 = 0xFF000000;
            if (items < 20) {
                num = items / 20.0f;
                col = 0xFF888888;
            } else if (items < 30) {
                num = (items - 20.0f) / 10.0f;
                col = 0xFF0000FF;
                col2 = 0xFF888888;
            } else if (items < 40) {
                num = (items - 30.0f) / 10.0f;
                col = 0xFF00FFCC;
                col2 = 0xFF0000FF;
            } else if (items < 50) {
                num = (items - 40.0f) / 10.0f;
                col = 0xFF00FF00;
                col2 = 0xFF00FFCC;
            } else if (items < 60) {
                num = (items - 50.0f) / 10.0f;
                col = 0xFFFFCC00;
                col2 = 0xFF00FF00;
            } else {
                num = 1.0f;
                col = 0xFFFFFF00;
                col2 = 0xFFFFCC00;
            }
            ImGuiIO& io = ImGui::GetIO();
            float x_ratio = io.DisplaySize.x / 1280.0f;
            float y_ratio = io.DisplaySize.y / 960.0f;

            float xpos = game->battle->player->motion.state.position.x * 2.0f * x_ratio + 448.0f * x_ratio;
            float ypos = game->battle->player->motion.state.position.y * 2.0f * y_ratio + 32.0f * y_ratio;
            p->PushClipRect({ 64.0f * x_ratio, 32.0f * y_ratio }, { 832.0f * x_ratio, 928.0f * y_ratio });
            const float bar_xszhalf = 48.0f * x_ratio;
            const float bar_yszhalf = 4.0f * y_ratio;
            const float bar_yofs = 48.0f * y_ratio;
            // st5 rev
            const auto& copy = game->compositor.copies[0];
            float stage_y_rev = copy.scale.y, stage_x_rev = copy.scale.x, stage_rotate = copy.rotation.z;
            auto GetXY_Revd = [stage_y_rev, stage_x_rev, stage_rotate, y_ratio, x_ratio](ImVec2 pos) -> ImVec2 {
                float &x = pos.x, &y = pos.y;
                float dx = x - 448.0f * x_ratio, dy = y - 480.0f * y_ratio;
                if (stage_rotate != 0.0f) {

                    float c = cosf(stage_rotate);
                    float s = sinf(stage_rotate);
                    float a = dx * c - dy * s;
                    float b = dx * s + dy * c;
                    dx = a;
                    dy = b;
                }
                dx *= stage_x_rev;
                dy *= stage_y_rev;
                return { dx + 448.0f * x_ratio, dy + 480.0f * y_ratio };
            };
            auto AddQuadFilled_Revd = [stage_y_rev, stage_x_rev, stage_rotate, y_ratio, x_ratio, p, GetXY_Revd](ImVec2 pmin, ImVec2 pmax, uint32_t col) -> void {
                ImVec2 p3 = { pmax.x, pmin.y }, p4 = { pmin.x, pmax.y };
                p->AddQuadFilled(GetXY_Revd(pmin), GetXY_Revd(p3), GetXY_Revd(pmax), GetXY_Revd(p4), col);
            };
            auto AddQuad_Revd = [stage_y_rev, stage_x_rev, stage_rotate, y_ratio, x_ratio, p, GetXY_Revd](ImVec2 pmin, ImVec2 pmax, uint32_t col) -> void {
                ImVec2 p3 = { pmax.x, pmin.y }, p4 = { pmin.x, pmax.y };
                p->AddQuad(GetXY_Revd(pmin), GetXY_Revd(p3), GetXY_Revd(pmax), GetXY_Revd(p4), col);
            };
            // shadow
            {
                ImVec2 pmin, pmax;
                if (items >= 20) {
                    pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    pmax = { pmin.x + bar_xszhalf * 2.0f, pmin.y + bar_yszhalf * 2.0f };
                } else {
                    pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    pmax = { pmin.x + bar_xszhalf * 2.0f * num, pmin.y + bar_yszhalf * 2.0f };
                }
                pmin.x += 1.0f;
                pmin.y += 1.0f;
                pmax.x += 1.0f;
                pmax.y += 1.0f;
                AddQuadFilled_Revd(pmin, pmax, col2);
            }
            {
                ImVec2 pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                ImVec2 pmax = { pmin.x + bar_xszhalf * 2.0f * num, pmin.y + bar_yszhalf * 2.0f };
                AddQuadFilled_Revd(pmin, pmax, col);
                if (border) {
                    ImVec2 pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    ImVec2 pmax = { pmin.x + bar_xszhalf * 2.0f, pmin.y + bar_yszhalf * 2.0f };
                    AddQuad_Revd(pmin, pmax, 0xFFFFFF00);
                } else {
                    ImVec2 pmin = { xpos - bar_xszhalf, ypos - bar_yofs - bar_yszhalf };
                    ImVec2 pmax = { pmin.x + bar_xszhalf * 2.0f, pmin.y + bar_yszhalf * 2.0f };
                    AddQuad_Revd(pmin, pmax, 0xFFCCCCCC);
                }
            }
            p->PopClipRect();
        }
    }

    MOD_HOOK(touhou::sdl::Renderer::commit, AFTER_CALL, &glBlitFramebuffer)
    void THGuiUpdate()
    {
        if (!game || !THGuiCreate()) return;
        auto* saved = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(g_gameGuiContext);
        GameGuiBegin(IMPL_SDL_GL, !THAdvOptWnd::singleton().IsOpen());
        THGuiPrac::singleton().Update();
        THGuiSP::singleton().Update();
        THOverlay::singleton().Update();
        TH14InGameInfo::singleton().Update();
        THAdvOptWnd::singleton().FpsUpd();

        auto p = ImGui::GetOverlayDrawList();
        RenderBtHitbox(p);
        if (g_adv_igi_options.th14_showDropBar) RenderHitBar(p);
        {
            if (THAdvOptWnd::singleton().forceBossMoveDown) {
                auto sz = ImGui::CalcTextSize(S(TH_BOSS_FORCE_MOVE_DOWN));
                p->AddRectFilled({ 120.0f, 0.0f }, { sz.x + 120.0f, sz.y }, 0xFFCCCCCC);
                p->AddText({ 120.0f, 0.0f }, 0xFFFF0000, S(TH_BOSS_FORCE_MOVE_DOWN));
            }
        }

        if (g_adv_igi_options.show_keyboard_monitor && Playing()) {
            g_adv_igi_options.keyboard_style.size = { 36.0f, 36.0f };
            KeysHUD(14, { 1280.0f, 0.0f }, { 840.0f, 0.0f }, g_adv_igi_options.keyboard_style);
        }

        RenderLockTimer(p);
        GameUpdateOuter(p, 14);

        GameGuiEnd(THAdvOptWnd::StaticUpdate() || THGuiPrac::singleton().IsOpen() || THGuiSP::singleton().IsOpen());
        GameGuiRender(IMPL_SDL_GL);
        ImGui::SetCurrentContext(saved);
    }


    static void RestoreTools();
    MOD_HOOK(th11::GameSession::activate_title, HEAD)
    void th14_param_reset(th11::GameSession& self)
    {
        game = &self;
        thPracParam.Reset();
        if (!g_gameGuiContext) return;
        RestoreTools();
        THGuiRep::singleton().State(1);
        THAdvOptWnd::singleton().ToggleLock(false);
    }

    MOD_HOOK(th11::TitleMenu::update, HEAD)
    void th14_input(uint32_t pressed, uint32_t repeat)
    {
        pressedKeys = pressed;
        repeatedKeys = repeat;
    }

    MOD_HOOK(th11::TitleMenu::practice, CANCEL_IF)
    bool th14_prac_menu(th11::TitleMenu& self, uint32_t pressed)
    {
        if (!g_gameGuiContext) return false;
        auto& selection = self.selection;
        auto state = [&](int i) { THGuiPrac::singleton().State(i, selection.difficulty, selection.partner); };
        if (self.substate == 0) {
            THAdvOptWnd::singleton().ToggleLock(false);
            state(1);
        }
        if (self.substate != 2) return false;
        state(2);
        if (pressed & 0x102) {
            state(4);
            self.step(4);
            self.sounds.push_back(11);
        } else if (pressed & 0x80001) {
            state(3);
            self.cursor.selected = thPracParam.stage;
            self.step(3);
            self.sounds.push_back(10);
            self.sounds.push_back(50);
            self.music_fade = 0;
            selection.practice_start = 0;
        }
        return true;
    }

    MOD_HOOK(th11::TitleMenu::spell_difficulty_th14, CANCEL_IF)
    bool th14_spell_menu(th11::TitleMenu& self, uint32_t pressed)
    {
        if (!g_gameGuiContext || self.substate != 2 || unsigned(self.cursor.selected) >= self.spell_choices.size()) return false;
        auto& ui = THGuiSP::singleton();
        if (!ui.mState && !(pressed & 0x80001)) return false;
        int spell = self.spell_choices[self.cursor.selected];
        if (spell < 0) return false;
        if (!ui.mState) thPracParam.Reset();
        if (ui.State(spell)) {
            self.family(262 + self.cursor.selected, 6);
            self.step(3);
            self.sounds.push_back(10);
            self.music_fade = 0;
            self.sounds.push_back(50);
        }
        return true;
    }

    static uint32_t ReadWord(const uint8_t* p)
    {
        uint32_t word;
        std::memcpy(&word, p, sizeof word);
        return word;
    }

    void THAdvOptWnd::WriteRecords(std::vector<uint8_t>& out, bool repair)
    {
        auto& laser = THMarisaLaser::singleton();
        const auto& records = repair ? laser.mRecordsRecover : laser.mRecordsNormal;
        if ((!repair && laser.mState != 1) || records.empty() || records.size() > (UINT32_MAX - 12) / 20) return;
        uint32_t length = 12 + 20 * uint32_t(records.size());
        auto start = out.size();
        if (start > UINT32_MAX - length) return;
        out.resize(start + length);
        auto* p = out.data() + start;
        std::memcpy(p, "USER", 4);
        std::memcpy(p + 4, &length, 4);
        std::memcpy(p + 8, "RECR", 4);
        p += 12;
        for (const auto& r : records) {
            std::memcpy(p, &r.stage, 4);
            std::memcpy(p + 4, &r.frame, 4);
            std::memcpy(p + 8, &r.ordinal, 4);
            std::memcpy(p + 12, &r.value, 4);
            std::memcpy(p + 16, &r.fix, 4);
            p += 20;
        }
    }

    bool THAdvOptWnd::SaveReplayInternal()
    {
        if (sourceReplay.empty() || THMarisaLaser::singleton().mRecordsRecover.empty()) return false;
        auto repaired = sourceReplay;
        WriteRecords(repaired, true);
        const auto dir = std::filesystem::u8path(th11::runtime::save_path("replay"));
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        if (ec) return false;
        for (int i = 0; i < 10000; ++i) {
            auto path = dir / std::format("th14_ud{:04}.rpy", i);
            if (std::filesystem::exists(path, ec)) continue;
            if (ec) return false;
            std::ofstream file(path, std::ios::binary);
            file.write(reinterpret_cast<const char*>(repaired.data()), repaired.size());
            file.close();
            if (!file) return false;
            std::swprintf(mRepName, std::size(mRepName), L"th14_ud%04d.rpy", i);
            return true;
        }
        return false;
    }

    struct ToolEvent { uint32_t frame, flags; };
    static std::array<std::vector<ToolEvent>, 8> events;
    static size_t eventIndex;
    static unsigned previousTools;
    static bool playingBack;
    static unsigned Tools(unsigned flags, bool set);

    void THAdvOptWnd::SelectReplay(std::span<const uint8_t> data)
    {
        auto& laser = THMarisaLaser::singleton();
        laser.mRecordsPlayback.clear();
        sourceReplay.clear();
        mRepName[0] = 0;
        if (data.size() < 36) return;
        std::swprintf(mRepName, std::size(mRepName), L"th14 (%zu)", data.size());
        if (laser.mState == 3) sourceReplay.assign(data.begin(), data.end());
        for (size_t pos = ReadWord(data.data() + 12); pos >= 36 && pos <= data.size() - 12;) {
            auto* block = data.data() + pos;
            unsigned length = ReadWord(block + 4);
            if (std::memcmp(block, "USER", 4) || length < 12 || length > data.size() - pos) break;
            pos += length;
            if (!std::memcmp(block + 8, "RECR", 4) && (length - 12) % 20 == 0 && (length - 12) / 20 <= 65536) {
                auto& records = laser.mRecordsPlayback;
                records.clear();
                for (unsigned i = 12; i < length; i += 20) {
                    THMarisaLaser::record_t r;
                    r.stage = ReadWord(block + i);
                    r.frame = ReadWord(block + i + 4);
                    r.ordinal = ReadWord(block + i + 8);
                    r.value = std::bit_cast<float>(ReadWord(block + i + 12));
                    r.fix = int(ReadWord(block + i + 16));
                    if (r.stage >= 1 && r.stage <= 7 && (r.fix & 65535) < 10 && (unsigned(r.fix) >> 16) <= 38)
                        records.push_back(r);
                }
                records.sort();
                records.unique();
            }
            if (length >= 80 && ReadWord(block + 8) == 0x14 && !std::memcmp(block + 12, "PR14", 4)
                && ReadWord(block + 16) == 1 && (length - 80) % 12 == 0 && (length - 80) / 12 == ReadWord(block + 76)) {
                if (!thPracParam.mode && ReadWord(block + 20) && ReadWord(block + 20) <= 7) {
                    // Early web replays carried the menu as fourteen little-endian words.
                    auto field = [&](size_t i) { return int32_t(ReadWord(block + 20 + i * 4)); };
                    THPracParam prior{};
                    prior.mode = (game->playback.decoded()[10] & 2) ? 2 : 1;
                    prior.stage = field(0) - 1;
                    prior.section = field(1);
                    prior.phase = field(2);
                    prior.dlg = field(3) & 1;
                    prior.keepSpellDrops = field(3) & 2;
                    prior.faketype = (field(3) >> 2) & 3;
                    prior.life = field(4);
                    prior.life_fragment = field(5);
                    prior.bomb = field(6);
                    prior.bomb_fragment = field(7);
                    prior.power = field(8);
                    prior.value = field(9);
                    prior.graze = field(10);
                    prior.score = int64_t(field(11)) * 10;
                    prior.cycle = field(12);
                    prior.st6bs8_phase = field(13) / 100.f;
                    auto json = prior.GetJson();
                    if (!(game->playback.decoded()[10] & 3) || !thPracParam.ReadJson(json))
                        thPracParam.Reset();
                }
                for (unsigned i = 80; i < length; i += 12) {
                    auto st = ReadWord(block + i), frame = ReadWord(block + i + 4), flags = ReadWord(block + i + 8);
                    if (!st || st > 7 || flags > 0x01ffffff || (!events[st].empty() && events[st].back().frame >= frame)) break;
                    events[st].push_back({frame, flags});
                }
            }
        }
    }

    MOD_HOOK(th11::GameSession::begin_replay, BEFORE_CALL, &th11::GameSession::begin)
    void th14_replay(th11::GameSession& self, const uint8_t* data, uint32_t size)
    {
        game = &self;
        events = {};
        if (!THGuiCreate()) return;
        auto& rep = THGuiRep::singleton();
        rep.State(1);
        rep.State(2, {data, size});
        rep.State(3);
        THAdvOptWnd::singleton().SelectReplay({data, size});
    }

    MOD_HOOK(th11::GameSession::begin, HEAD)
    void th14_begin(th11::GameSession& self, bool replay, bool practice, uint32_t stage)
    {
        game = &self;
        if (!replay) {
            events = {};
            if (!practice && (self.menu_selection.flags & 48) != 32 && !(self.title && (self.title->selection.flags & 48) == 32))
                thPracParam.Reset();
        }
        if (thPracParam.mode == 1 && (stage != thPracParam.stage + 1 || !practice)) thPracParam.Reset();
        if (THGuiCreate()) {
            RestoreTools();
            if (replay) {
                previousTools = Tools(0, false);
                playingBack = true;
                Tools(0, true);
            }
            THAdvOptWnd::singleton().ToggleLock(true);
        }
    }

    MOD_HOOK(th11::GameSession::begin, BEFORE_CALL, &th11::GameSession::start_stage)
    void th14_patch_main(th11::GameSession& self)
    {
        if (self.state.spell_practice_id < 0 && thPracParam.mode == 2) thPracParam.Reset();
        if (self.state.replay || thPracParam.mode != 1) return;
        auto& economy = self.economy;
        economy.score_units = int(thPracParam.score / 10);
        economy.lives = thPracParam.life;
        economy.life_fragments = thPracParam.life_fragment;
        economy.th14_bombs = thPracParam.bomb;
        economy.th14_bomb_fragments = thPracParam.bomb_fragment;
        economy.th14_special_drop_count = thPracParam.cycle;
        economy.power = thPracParam.power;
        economy.point_value = thPracParam.value * 100;
        economy.graze = thPracParam.graze;
    }

    MOD_HOOK(th11::EclProgram::attach_resource, TAIL)
    void th14_patch_stage(th11::EclProgram& self, int result)
    {
        if (result || !game || !self.error.empty() || !thPracParam.mode || !(thPracParam.section || thPracParam.phase)) return;
        std::vector<std::span<uint8_t>> files;
        for (auto& resource : self.files) files.emplace_back(resource->bytes);
        ECLHelper ecl;
        ecl.SetBaseAddr(files);
        if (thPracParam.mode == 1) THSectionPatch(ecl);
        else if (game->state.spell_practice_id >= 0) THPatchSP(ecl, game->state.spell_practice_id);
        if (!ecl.valid) self.error = "TH14 practice section outside ECL";
    }

    MOD_HOOK(th11::sdl::AudioDevice::music, HANDLED_IF)
    bool th14_everlasting_bgm(th11::sdl::AudioDevice& self, int& track)
    {
        if (!game || !game->state.stage || !g_gameGuiContext || game->state.demo) return false;
        const auto stage = game->state.stage;
        if (!game->state.frame && track == th11::stage_music(stage) && THBGMTest())
            track = th11::stage_music(stage, true);
        if (!*THOverlay::singleton().mElBgm || !thPracParam.mode || game->state.replay) return false;
        const int current = self.current_music();
        return current >= 0 && (track < 0 || current == track);
    }

    MOD_HOOK(th11::sdl::AudioDevice::fade_music, CANCEL_IF)
    bool th14_fade()
    {
        return game && game->state.stage && g_gameGuiContext && !game->state.replay &&
               thPracParam.mode && *THOverlay::singleton().mElBgm;
    }

    MOD_HOOK(th11::ReplayRecorder::save, TAIL)
    void th14_save(std::vector<uint8_t>& out)
    {
        if (thPracParam.mode) THSaveReplay(out, UINT32_MAX);
        THAdvOptWnd::singleton().WriteRecords(out, false);
        uint32_t count = 0;
        for (auto& stage : events) count += uint32_t(stage.size());
        if (!count) return;
        auto put = [&](uint32_t word) {
            auto n = out.size();
            out.resize(n + 4);
            std::memcpy(out.data() + n, &word, 4);
        };
        put(0x52455355); put(80 + count * 12); put(0x14); put(0x34315250); put(1);
        // PRAC is authoritative for menu parameters. PR14 stores per-frame tool changes.
        for (int i = 0; i < 14; ++i) put(0);
        put(count);
        for (unsigned i = 1; i < events.size(); ++i)
            for (auto& e : events[i]) { put(i); put(e.frame); put(e.flags); }
    }

    MOD_HOOK(th11::shot_th14_beam_hit, REDIRECT_CALL, &th11::NativeStackTh14::fallback_bits, 1)
    uint32_t th14_laser(uint32_t scratch) noexcept
    {
        const auto original = th11::NativeStackTh14::fallback_bits(scratch);
        if (!game || game->state.character != 1) return original;
        return THMarisaLaser::singleton().Access(g_adv_igi_options.th14_fixMarisaBug ? 0 : original);
    }

    static unsigned Tools(unsigned flags, bool set)
    {
        auto& overlay = THOverlay::singleton();
        auto& adv = THAdvOptWnd::singleton();
        Gui::GuiHotKey* keys[]{ &overlay.mMuteki, &overlay.mInfLives, &overlay.mInfBombs,
            &overlay.mInfPower, &overlay.mTimeLock, &overlay.mAutoBomb, &overlay.mEnemyMuteki };
        unsigned mask = 0;
        for (unsigned i = 0; i < std::size(keys); ++i) {
            if (set) keys[i]->Toggle((flags >> i) & 1);
            if (**keys[i]) mask |= 1u << i;
        }
        bool* opts[]{ &g_input_opt.is_auto_shooting, &g_input_opt.disable_zkey, &g_input_opt.disable_xkey,
            &g_input_opt.force_shiftkey, &g_input_opt.disable_shiftkey, &g_adv_igi_options.map_inf_life_to_no_continue,
            &g_adv_igi_options.th14_fixMarisaBug, &adv.forceBossMoveDown, &adv.mOptCtx.all_clear_bonus };
        for (unsigned i = 0; i < std::size(opts); ++i) {
            auto flag = 128u << i;
            if (set) *opts[i] = (flags & flag) != 0;
            if (*opts[i]) mask |= flag;
        }
        if (set) g_bossMoveDownRange = std::min(flags >> 16, 500u) / 500.f;
        if (adv.forceBossMoveDown) mask |= unsigned(g_bossMoveDownRange * 500.f + 0.5f) << 16;
        return mask;
    }

    static void RestoreTools()
    {
        if (playingBack) Tools(previousTools, true);
        playingBack = false;
    }

    unsigned practice_state(unsigned query, unsigned value)
    {
        if (!g_gameGuiContext || !game) return 0;
        if (query == 1 || query == 2) return Tools(value, query == 2 && !game->state.replay && !game->state.demo);
        return 0;
    }

    MOD_HOOK(th11::ReplayRecorder::tick, HEAD)
    void th14_record_tools(th11::ReplayRecorder& self)
    {
        if (!self.selected || self.selected >= events.size()) return;
        auto& history = events[self.selected];
        auto frame = self.stages[self.selected].frames;
        if (!frame) history.clear();
        const auto mask = Tools(0, false);
        if ((history.empty() ? 0u : history.back().flags) != mask) history.push_back({frame, mask});
    }

    MOD_HOOK(th11::Replay::tick, HEAD)
    void th14_replay_tools(th11::Replay& self)
    {
        if (!playingBack || self.selected_stage() >= events.size()) return;
        auto& history = events[self.selected_stage()];
        if (!self.frame()) {
            eventIndex = 0;
            Tools(0, true);
        }
        while (eventIndex < history.size() && history[eventIndex].frame <= self.frame())
            Tools(history[eventIndex++].flags, true);
    }

    // Both demo entry and the complementary title input check use this limit.
    MOD_HOOK(th11::GameSession::update_impl, MODIFY_CONSTANT, 1800, 2)
    int th14_disable_demo(int limit) { return 0x7fffffff; }

    MOD_HOOK(th11::GameSession::update_impl, HEAD)
    void th14_player_state(th11::GameSession& self, const th11::GameSessionInput& input)
    {
        game = &self;
        pressedKeys = input.pressed;
        repeatedKeys = 0;
        if (g_adv_igi_options.show_keyboard_monitor) RecordKey(14, input.held);
    }

    MOD_HOOK(th11::GameSession::start_stage, HEAD)
    void th14_reset_info()
    {
        if (!g_gameGuiContext) return;
        auto& info = TH14InGameInfo::singleton();
        info.mMissCount = info.mBombCount = 0;
        info.m05Count = info.m08Count = info.m12Count = info.m16Count = info.m20Count = 0;
        g_lock_timer = 0;
        g_lock_timer_flag = false;
    }

    MOD_HOOK(th11::PlayerFrame::hit, HANDLED_IF)
    bool th14_muteki() { return *THOverlay::singleton().mMuteki; }

    MOD_HOOK(th11::PlayerFrame::die, GUARD_STORE, &th11::GameEconomy::lives)
    bool th14_lives(th11::PlayerFrame& self)
    {
        ++TH14InGameInfo::singleton().mMissCount;
        return !*THOverlay::singleton().mInfLives ||
            (g_adv_igi_options.map_inf_life_to_no_continue && self.economy.lives != 0);
    }

    static int deathPower;
    MOD_HOOK(th11::player_th14_death_drops, HEAD)
    void th14_power(th11::GameEconomy& economy) { deathPower = economy.power; }

    MOD_HOOK(th11::player_th14_death_drops, TAIL)
    void th14_restore_power(th11::GameEconomy& economy)
    {
        if (*THOverlay::singleton().mInfPower) economy.power = deathPower;
    }

    MOD_HOOK(th11::PlayerFrame::start_special, GUARD_STORE, &th11::GameEconomy::th14_bombs)
    bool th14_bombs()
    {
        ++TH14InGameInfo::singleton().mBombCount;
        return !*THOverlay::singleton().mInfBombs;
    }

    static bool BombAvailable(bool available)
    {
        if (available || !Playing() || !*THOverlay::singleton().mInfBombs) return available;
        auto& input = game->battle->player->input;
        return !input.movement.bomb && input.special_available && !input.special_active;
    }
    MOD_HOOK(th11::PlayerFrame::active_frame, MODIFY_VARIABLE, "available", 1)
    bool th14_bomb_check(bool available) { return BombAvailable(available); }

    MOD_HOOK(th11::PlayerFrame::update, MODIFY_VARIABLE, "available", 1)
    bool th14_deathbomb_check(bool available) { return BombAvailable(available); }

    MOD_HOOK(th11::PlayerFrame::update, MODIFY_VARIABLE, "bomb_trigger", 1)
    unsigned th14_auto_bomb(unsigned pressed) { return *THOverlay::singleton().mAutoBomb ? pressed | 2u : pressed; }

    MOD_HOOK(th11::EnemyGlobals::floating, CANCEL_WITH)
    std::optional<double> th14_fake_type(th11::EnemyGlobals& self, int id)
    {
        if (id == -9945 && thPracParam.mode == 1 && thPracParam.stage == 3 && thPracParam.faketype)
            return self.environment.character * 2 + thPracParam.faketype - 1;
        return {};
    }

    MOD_HOOK(th11::enemy_frame, REDIRECT_CALL, &th11::EnemyFrameWorld::th14_damage_dialogue, 1)
    bool th14_enemy(const th11::EnemyFrameWorld& world)
    {
        return *THOverlay::singleton().mEnemyMuteki || world.th14_damage_dialogue();
    }

    MOD_HOOK(th11::enemy_frame, GUARD_RECEIVER, &th11::Timer::tick, &th11::EnemyState::timer_2bc)
    bool th14_timer(th11::EnemyState& e)
    {
        bool lock = (e.flags & 0x800000) && *THOverlay::singleton().mTimeLock;
        if (lock) g_lock_timer_flag = true;
        return !lock;
    }

    MOD_HOOK(th11::SpellController::update, GUARD_RECEIVER, &th11::Timer::tick, &th11::SpellController::timer)
    bool th14_spell_time() { return !*THOverlay::singleton().mTimeLock; }

    MOD_HOOK(th11::SpellController::update, GUARD_STORE, &th11::EnemyFrameWorld::spell_bonus)
    bool th14_spell_bonus() { return !*THOverlay::singleton().mTimeLock; }

    MOD_HOOK(th11::SpellController::queue_text, MODIFY_CONSTANT, 100, 2)
    int th14_master(int limit) { return g_adv_igi_options.disable_master_autoly ? INT_MAX : limit; }

    MOD_HOOK(th11::enemy_th14_state_command, AFTER_MEMBER_STORE, &th11::EnemyState::clamp_size, &th11::Vec2::y)
    void th14_bossmovedown(th11::EnemyState& e)
    {
        if (!THAdvOptWnd::singleton().forceBossMoveDown) return;
        const float diff = e.clamp_size.y * g_bossMoveDownRange;
        e.clamp_center.y += diff * .5f;
        e.clamp_size.y -= diff;
    }

    MOD_HOOK(th11::StageCompletion::complete, BEFORE_FIELD, &th11::StageCompletionMode::practice)
    void th14_all_clear(th11::StageCompletion& self)
    {
        auto& mode = self.mode;
        if (mode.stage != 6 || !(mode.practice || mode.replay_practice) ||
            !THAdvOptWnd::singleton().AllClearBonus() || self.economy.difficulty >= 4) return;
        int bonus = self.economy.lives * 10000000 + self.economy.th14_bombs * 3000000;
        self.economy.add_score(bonus);
        self.state.displayed_bonus += bonus;
    }

    MOD_HOOK(th11::ItemRewards::th14_combo_settle, HEAD)
    void th14_count(th11::ItemRewards& self)
    {
        auto& info = TH14InGameInfo::singleton();
        int count = self.state.th14_combo.count;
        if (count >= 60) ++info.m20Count;
        else if (count >= 50) ++info.m16Count;
        else if (count >= 40) ++info.m12Count;
        else if (count >= 30) ++info.m08Count;
        else if (count >= 20) ++info.m05Count;
    }
}
#endif
}
