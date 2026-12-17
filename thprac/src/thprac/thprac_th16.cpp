#include "thprac_games.h"
#ifdef THPRAC_PORTABLE
#include "thprac_version.h"
#include <cstdio>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include "Application.hpp"
#include "RuntimePaths.hpp"
#include "hooks.hpp"
#include "Renderer.hpp"
#include "portable/sdl.hpp"
#include "thprac_games_hooks.h"
#include <filesystem>
#endif
#include "thprac_utils.h"
#include <format>


namespace THPrac {
#ifdef THPRAC_PORTABLE
static th16::sdl::Application* game_state;
static const std::string& SaveDirectory() { return game_state->session.save_directory; }
#ifdef _WIN32
std::wstring LauncherGetDataDir()
{
    return std::filesystem::u8path(SaveDirectory()).wstring() + L"\\";
}
#else
std::string LauncherGetDataDir() { return SaveDirectory() + "/"; }
#endif
#endif
namespace TH16 {
#ifdef THPRAC_PORTABLE
    static uint32_t pressedKeys, repeatedKeys;
    static bool Playing() { return game_state && game_state->session.game_live; }
#endif
    enum addrs {
        STAGE_NUM = 0x4a5790,
        CHARACTER = 0x4a57a4,
        SUBSHOT = 0x4a57ac,
        ENEMY_MANAGER_PTR = 0x4a6dc0,
        PLAYER_PTR = 0x4a6ef8,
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
        int32_t bomb;
        int32_t bomb_fragment;
        int32_t season_gauge;
        int32_t power;
        int32_t value;
        int32_t graze;
        bool dlg;
        bool bug_fix;

        float season_gauge_percent;

        bool _playLock = false;
        void Reset()
        {
            memset(this, 0, sizeof(THPracParam));
        }
        bool ReadJson(std::string& json)
        {
            ParseJson();

            ForceJsonValue(game, "th16");
            GetJsonValue(mode);
            GetJsonValue(stage);
            GetJsonValue(section);
            GetJsonValue(phase);
            GetJsonValueEx(dlg, Bool);

            GetJsonValue(score);
            GetJsonValue(life);
            GetJsonValue(bomb);
            GetJsonValue(bomb_fragment);
            GetJsonValue(season_gauge);
            GetJsonValue(power);
            GetJsonValue(value);
            GetJsonValue(graze);
            GetJsonValue(season_gauge_percent);
            GetJsonValueEx(bug_fix, Bool);

#ifdef THPRAC_PORTABLE
            if (season_gauge < 0 || season_gauge > 6 || season_gauge_percent < 0 ||
                season_gauge_percent > 1 || (mode == 2 && (phase < 0 || phase > 3))) return false;
#endif
            return true;
        }
        std::string GetJson()
        {
            if (mode == 1) {
                CreateJson();

                AddJsonValueEx(version, GetVersionStr(), jalloc);
                AddJsonValueEx(game, "th16", jalloc);
                AddJsonValue(mode);
                AddJsonValue(stage);
                if (section)
                    AddJsonValue(section);
                if (phase)
                    AddJsonValue(phase);
                if (dlg)
                    AddJsonValue(dlg);

                AddJsonValue(score);
                AddJsonValue(life);
                AddJsonValue(bomb);
                AddJsonValue(bomb_fragment);
                AddJsonValue(season_gauge);
                AddJsonValue(power);
                AddJsonValue(value);
                AddJsonValue(graze);
                AddJsonValue(season_gauge_percent);

                ReturnJson();
            } else if (mode == 2) {
                CreateJson();

                AddJsonValueEx(version, GetVersionStr(), jalloc);
                AddJsonValueEx(game, "th16", jalloc);
                AddJsonValue(mode);

                AddJsonValue(season_gauge);
                if (phase)
                    AddJsonValue(phase);
                if (bug_fix)
                    AddJsonValue(bug_fix);

                ReturnJson();
            }

            CreateJson();
            (void)jalloc;
            ReturnJson();
        }
    };
    THPracParam thPracParam {};
    int32_t thSubSeasonB = -1;

    class THGuiPrac : public Gui::GameGuiWnd {
        THGuiPrac() noexcept
        {
            *mMode = 1;
            *mLife = 8;
            *mBomb = 8;
            *mSeasonGauge = 6;
            *mSeasonGaugePercent = 0;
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
        THPRAC_NOINLINE void State(int state, int difficulty)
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
#else
                mDiffculty = *((int32_t*)0x49f274);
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

                thPracParam.score = *mScore;
                thPracParam.life = *mLife;
                thPracParam.bomb = *mBomb;
                thPracParam.bomb_fragment = *mBombFragment;
                thPracParam.season_gauge = *mSeasonGauge;
                thPracParam.season_gauge_percent = *mSeasonGaugePercent;
                thPracParam.power = *mPower;
                thPracParam.value = *mValue;
                thPracParam.graze = *mGraze;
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
                SetPosRel(0.27f, 0.18f);
                SetItemWidthRel(-0.100f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_EN_US:
                SetSizeRel(0.6f, 0.79f);
                SetPosRel(0.215f, 0.18f);
                SetItemWidthRel(-0.100f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_JA_JP:
                SetSizeRel(0.56f, 0.81f);
                SetPosRel(0.230f, 0.18f);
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
            if (section == TH16_ST6_SPRING_FINAL || section == TH16_ST6_SUMMER_FINAL || section == TH16_ST6_WINTER_FINAL || section == TH16_ST7_END_S10) {
                return TH_SPELL_PHASE2;
            } else if (section == 10000 + 4 * 100 + 6) {
                return TH_PHASE_INF_MODE;
            } else if (section == TH16_ST6_AUTUMN_FINAL) {
                return TH16_AUTUMN_SPELL;
            }
            return nullptr;
        }
        void PracticeMenu()
        {
            mMode();
            if (mStage())
                *mSection = *mChapter = 0;
            if (*mMode == 1) {
                int mbs = -1;
                if (*mStage == 5) { // Counting from 0
                    mbs = 2;
                    if (*mWarp == 2)
                        *mWarp = 0;
                }
                if (mWarp(mbs))
                    *mSection = *mChapter = *mPhase = 0;
                if (*mWarp) {
                    SectionWidget();
                    mPhase(TH_PHASE, SpellPhase());
                }

                mLife();
                mBomb();
                mBombFragment();
                mSeasonGauge();
                auto s = std::format("{:.1f}%%", *mSeasonGaugePercent * 100);
                mSeasonGaugePercent(s.c_str());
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
            case TH16_ST1_BOSS1:
            case TH16_ST2_BOSS1:
            case TH16_ST3_BOSS1:
            case TH16_ST4_BOSS1:
            case TH16_ST5_BOSS1:
            case TH16_ST6_BOSS1:
            case TH16_ST7_END_NS1:
            case TH16_ST7_MID1:
                return true;
            default:
                return false;
            }
        }
        void SectionWidget()
        {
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
            case 3: // Mid boss & End boss
                if (mSection(TH_WARP_SELECT[*mWarp],
                        th_sections_cba[*mStage][*mWarp - 2],
                        th_sections_str[::THPrac::Gui::LocaleGet()][mDiffculty]))
                    *mPhase = 0;
                if (SectionHasDlg(th_sections_cba[*mStage][*mWarp - 2][*mSection]))
                    mDlg();
                break;
            case 4:
            case 5: // Non-spell & Spellcard
                if (mSection(TH_WARP_SELECT[*mWarp],
                        th_sections_cbt[*mStage][*mWarp - 4],
                        th_sections_str[::THPrac::Gui::LocaleGet()][mDiffculty]))
                    *mPhase = 0;
                if (SectionHasDlg(th_sections_cbt[*mStage][*mWarp - 4][*mSection]))
                    mDlg();
                break;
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

        Gui::GuiSlider<int, ImGuiDataType_S32> mChapter { TH_CHAPTER, 0, 0 };
        Gui::GuiDrag<int64_t, ImGuiDataType_S64> mScore { TH_SCORE, 0, 9999999990, 10, 100000000 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mLife { TH_LIFE, 0, 8 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mBomb { TH_BOMB, 0, 8 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mBombFragment { TH_BOMB_FRAGMENT, 0, 4 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mSeasonGauge { TH16_SEASON_GAUGE, 0, 6 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mPower { TH_POWER, 100, 400 };
        Gui::GuiDrag<int, ImGuiDataType_S32> mValue { TH_VALUE, 0, 999990, 10, 100000 };
        Gui::GuiDrag<int, ImGuiDataType_S32> mGraze { TH_GRAZE, 0, 999999, 1, 100000 };

        Gui::GuiSlider<float, ImGuiDataType_Float> mSeasonGaugePercent { TH16_SEASON_GAUGE_PERCENT, 0, 1.0,0.001,0.1};

        Gui::GuiNavFocus mNavFocus { TH_STAGE, TH_MODE, TH_WARP, TH_DLG,
            TH_MID_STAGE, TH_END_STAGE, TH_NONSPELL, TH_SPELL, TH_PHASE, TH_CHAPTER,
            TH_SCORE, TH_LIFE, TH_BOMB, TH_BOMB_FRAGMENT, TH16_SEASON_GAUGE, TH16_SEASON_GAUGE_PERCENT,
            TH_POWER, TH_VALUE, TH_GRAZE };

        friend class THGuiRep;
        static constexpr int mChapterSetup[7][2] {
            { 2, 2 },
            { 4, 0 },
            { 4, 2 },
            { 3, 3 },
            { 5, 3 },
            { 3, 0 },
            { 4, 4 },
        };


        int mDiffculty = 0;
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
            mParamStatus = ReplayLoadParam(bytes, mRepParam, "t16r",
                THGuiPrac::mChapterSetup, th_sections_cba, th_sections_cbt, -1, true);
            if (!mParamStatus) mRepParam.Reset();
        }
#else
        void CheckReplay()
        {
            uint32_t index = GetMemContent(0x4a6f20, 0x5b48);
            char* repName = (char*)GetMemAddr(0x4a6f20, index * 4 + 0x5b50, 0x21c);
            std::wstring repDir(mAppdataPath);
            repDir.append(L"\\ShanghaiAlice\\th16\\replay\\");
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
            mInfSubPower.SetTextOffsetRel(x_offset_1, x_offset_2);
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
            mInfSubPower();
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

        Gui::GuiHotKey mInfSubPower { TH_INFSUBP, "F5", VK_F5 };

        Gui::GuiHotKey mAutoBomb { TH_AUTOBOMB, "F7", VK_F7 };

    public:
        Gui::GuiHotKey mInfLives { TH_INFLIVES2, "F2", VK_F2 };

        Gui::GuiHotKey mTimeLock { TH_TIMELOCK, "F6", VK_F6 };

        Gui::GuiHotKey mElBgm { TH_EL_BGM, "F8", VK_F8 };
        Gui::GuiHotKey mInGameInfo { THPRAC_INGAMEINFO, "F9", VK_F9 };

        Gui::GuiHotKey mEnemyMuteki { TH_ENEMY_MUTEKI, "U", 'U' };
#else
        HOTKEY_DEFINE(mMuteki, TH_MUTEKI, "F1", VK_F1)
        PATCH_HK(0x443fe1, "01")
        HOTKEY_ENDDEF();

        HOTKEY_DEFINE(mInfBombs, TH_INFBOMBS, "F3", VK_F3)
        PATCH_HK(0x40db83, "909090")
        HOTKEY_ENDDEF();

        HOTKEY_DEFINE(mInfPower, TH_INFPOWER, "F4", VK_F4)
        PATCH_HK(0x442749, "909090909090")
        HOTKEY_ENDDEF();

        HOTKEY_DEFINE(mInfSubPower, TH_INFSUBP, "F5", VK_F5)
        PATCH_HK(0x40DCA8, "90909090909090909090"),
        PATCH_HK(0x40DCCC, "9090909090")
        HOTKEY_ENDDEF();

        HOTKEY_DEFINE(mAutoBomb, TH_AUTOBOMB, "F7", VK_F7)
        PATCH_HK(0x4427a1, "c6")
        HOTKEY_ENDDEF();
        
    public:
        Gui::GuiHotKey mInfLives { TH_INFLIVES2, "F2", VK_F2 };

        HOTKEY_DEFINE(mTimeLock, TH_TIMELOCK, "F6", VK_F6)
        PATCH_HK(0x417965, "eb"),
        PATCH_HK(0x41d4ef, "058d"),
        EHOOK_HK(0x473995, 4, { // freeze ECL sub time for stage's MainLatter
            const uint32_t subID = *(uint32_t*)(pCtx->Edi+0x4);
            const uint32_t stage = GetMemContent(STAGE_NUM) - 1;
            constexpr uint8_t mainLatterIDs[7] = { 0, 0, 0, 92, 122, 0, 0 };

            if (mainLatterIDs[stage] && subID == mainLatterIDs[stage]) {
                const bool bossExists = (bool)GetMemContent(ENEMY_MANAGER_PTR, 0xc + 0x3c);

                if (bossExists) // skip increasing sub time
                    pCtx->Eip = 0x473999;
            }
        })
        HOTKEY_ENDDEF();

        Gui::GuiHotKey mElBgm { TH_EL_BGM, "F8", VK_F8 };
        Gui::GuiHotKey mInGameInfo { THPRAC_INGAMEINFO, "F9", VK_F9 };

        HOTKEY_DEFINE(mEnemyMuteki, TH_ENEMY_MUTEKI, "U", 'U')
        PATCH_HK(0x41A716, "9090"),
        PATCH_HK(0x41A6E2, "909090")
        HOTKEY_ENDDEF();
#endif
    };

    class TH16InGameInfo : public Gui::GameGuiWnd {
        TH16InGameInfo() noexcept
        {
            SetTitle("igi");
            SetFade(0.9f, 0.9f);
            SetPosRel(900.0f / 1280.0f, 500.0f / 960.0f);
            SetSizeRel(340.0f / 1280.0f, 0.0f);
            SetWndFlag(ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | 
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | 0);
            OnLocaleChange();
        }
        SINGLETON(TH16InGameInfo)

    public:
        int32_t mMissCount;
        int32_t mBombCount;
        int32_t mReleaseCount;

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
            const auto& globals = game_state->session.globals;
            int32_t cur_player_type = globals.shot;
            int32_t cur_player_type2 = globals.season;
            int32_t diff = globals.difficulty;
#else
            int32_t cur_player_type = (*(int32_t*)(0x4A57A4));
            int32_t cur_player_type2 = (*(int32_t*)(0x4A57AC));
            int32_t diff = *((int32_t*)0x4A57B4);
#endif
            auto diff_pl = std::format("{} ({}+{})", S(IGI_DIFF[diff]), S(IGI_PL_16[cur_player_type]), S(IGI_PL_16S[cur_player_type2]));
            auto diff_pl_sz = ImGui::CalcTextSize(diff_pl.c_str());

            ImGui::SetCursorPosX(ImGui::GetWindowSize().x * 0.5f - diff_pl_sz.x * 0.5f);
            ImGui::Text(diff_pl.c_str());


            ImGui::Columns(2);
            ImGui::Text(S(THPRAC_INGAMEINFO_MISS_COUNT));
            ImGui::NextColumn();
            ImGui::Text("%8d", mMissCount);
            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_BOMB_COUNT));
            ImGui::NextColumn();
            ImGui::Text("%8d", mBombCount);
            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_16_RELEASE_COUNT));
            ImGui::NextColumn();
            ImGui::Text("%8d", mReleaseCount);
        }

        virtual void OnPreUpdate() override
        {
#ifdef THPRAC_PORTABLE
            if (Playing()) {
                GameUpdateInner(16);
            } else {
            }

            if (*(THOverlay::singleton().mInGameInfo) && Playing()) {
                SetPosRel(900.0f / 1280.0f, 500.0f / 960.0f);
                SetSizeRel(340.0f / 1280.0f, 0.0f);
#else
            if (GetMemContent(PLAYER_PTR)) {
                GameUpdateInner(16);
            } else {
            }

            if (*(THOverlay::singleton().mInGameInfo) && GetMemContent(PLAYER_PTR)) {
                SetPosRel(900.0f / 1280.0f, 500.0f / 960.0f);
                SetSizeRel(340.0f / 1280.0f, 0.0f);
#endif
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
            *mSeasonGauge = 3;
            *mBugFix = true;

            SetFade(0.8f, 0.1f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            OnLocaleChange();
        }
        SINGLETON(THGuiSP)
    public:

#ifdef THPRAC_PORTABLE
        THPRAC_NOINLINE void State(int state, uint32_t spell_id, int* season = nullptr)
        {
#else
        __declspec(noinline) void State(int state)
        {
            uint32_t spell_id;
#endif
            switch (state) {
            case 0:
                break;
            case 1:
#ifndef THPRAC_PORTABLE
                spell_id = GetMemContent(0x4a6f20, GetMemContent(0x4a6f20, 0x5dcc) * 4 + 0x5dd0);
#endif
                if (mSpellId != spell_id) {
                    if ((mSpellId >= 106 && spell_id < 106) || (spell_id >= 106 && mSpellId < 106))
                        *mSubSeason = 0;
                    *mPhase = 0;
                    mSpellId = spell_id;
                }

                SetFade(0.8f, 0.1f);
                Open();
                thPracParam.Reset();
            case 2:
                break;
            case 3:
                SetFade(0.8f, 0.1f);
                Close();
                *mNavFocus = 0;

                // Fill Param
                thPracParam.mode = 2;
                thPracParam.season_gauge = *mSeasonGauge;
                thPracParam.season_gauge_percent = 0;
                thPracParam.phase = *mPhase;

                if (mSpellId >= 46 && mSpellId <= 69)
                    thPracParam.bug_fix = *mBugFix;
                else
                    thPracParam.bug_fix = false;

                break;
            case 4:
                Close();
                *mNavFocus = 0;
                break;
            case 5:
#ifdef THPRAC_PORTABLE
                if (season) *season = mSpellId < 106 ? *mSubSeason : 4;
#else
                if (mSpellId < 106)
                    *((int32_t*)0x4a57ac) = *mSubSeason;
                else
                    *((int32_t*)0x4a57ac) = 4;
#endif
                break;
            default:
                break;
            }
        }

    protected:
        virtual void OnLocaleChange() override
        {
            SetTitle(S(TH_SPELL_PRAC));
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                SetSizeRel(0.4f, 0.235f);
                SetPosRel(0.36f, 0.4f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_EN_US:
                SetSizeRel(0.4f, 0.22f);
                SetPosRel(0.36f, 0.4f);
                SetItemWidthRel(-0.125f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_JA_JP:
                SetSizeRel(0.4f, 0.235f);
                SetPosRel(0.36f, 0.4f);
                SetItemWidthRel(-0.110f);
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
        void PracticeMenu()
        {
            if (mSpellId < 106)
                mSubSeason(TH16_SUBSEASON, TH16_SUBSEASON_1);
            else
                mSubSeason(TH16_SUBSEASON, TH16_SUBSEASON_2);

            mSeasonGauge();

            if ((mSpellId >= 90 && mSpellId <= 105) || mSpellId == 118)
                mPhase(TH_PHASE, TH_SPELL_PHASE2);

            if (mSpellId >= 46 && mSpellId <= 69)
                mBugFix();

            mNavFocus();
        }

        unsigned int mSpellId = UINT_MAX;

        Gui::GuiCombo mSubSeason { TH16_SUBSEASON };
        Gui::GuiSlider<int, ImGuiDataType_S32> mSeasonGauge { TH16_SEASON_GAUGE_ALT, 0, 6 };
        Gui::GuiCheckBox mBugFix { TH16_BUGFIX };
        Gui::GuiCombo mPhase { TH_PHASE };

        Gui::GuiNavFocus mNavFocus { TH16_SUBSEASON, TH16_SEASON_GAUGE_ALT, TH16_BUGFIX, TH_PHASE };
    };

#ifdef THPRAC_PORTABLE
    float g_bossMoveDownRange = BOSS_MOVE_DOWN_RANGE_INIT;
#else
    PATCH_ST(th16_all_clear_bonus_1, 0x42e240, "eb0b909090");
    EHOOK_ST(th16_all_clear_bonus_2, 0x42e2c0, 7, {
        *(int32_t*)(GetMemAddr(0x4a6dcc, 0x170)) = *(int32_t*)(0x4a57b0);
        if (GetMemContent(0x4a5bec) & 0x10) {
            typedef void (*PScoreFunc)();
            PScoreFunc a = (PScoreFunc)0x43f500;
            a();
            pCtx->Eip = 0x42e245;
        }
    });
    constinit HookCtx scoreUncapHook = { .addr = 0x43E124, .data = PatchCode("81FAFFFFFFFFB8FFFFFFFF") };

    EHOOK_ST(th16_all_clear_bonus_3, 0x42e39b, 7, {
        *(int32_t*)(GetMemAddr(0x4a6dcc, 0x170)) = *(int32_t*)(0x4a57b0);
        if (GetMemContent(0x4a5bec) & 0x10) {
            typedef void (*PScoreFunc)();
            PScoreFunc a = (PScoreFunc)0x43f500;
            a();
            pCtx->Eip = 0x42e245;
        }
    });
    HOOKSET_DEFINE(th16_master_disable)
    PATCH_DY(th16_master_disable1a, 0x417E5C, "eb")
    PATCH_DY(th16_master_disable1b, 0x417E81, "eb")
    PATCH_DY(th16_master_disable1c, 0x417DC6, "00")
    HOOKSET_ENDDEF()

    // EHOOK_ST(th16_fix, 0x46E750, 1, {
    //     DWORD mgr; //[4C0F48]
    //     DWORD ret_addr;
    //     int target_layer;
    //     int vm_layer;
    //
    //     mgr = pCtx->Ecx;
    //     ret_addr = *(DWORD*)(pCtx->Esp);
    //     target_layer = *(DWORD*)(pCtx->Esp + 4);
    //
    //     DWORD node;
    //     DWORD next;
    //     DWORD vm;
    //     // ui/world ANM list
    //     for (node = *(DWORD*)(mgr + 0xDC); node; node = next) {
    //         next = *(DWORD*)(node + 4);
    //         vm = *(DWORD*)(node + 0);
    //
    //         if (vm) {
    //             vm_layer = *(DWORD*)(vm + 0x18);
    //             if (vm_layer >= 36 && vm_layer <= 42)
    //                 vm_layer -= 12;
    //
    //             if (vm_layer == target_layer) {
    //                 if ((*(BYTE*)(vm + 0x534) & 0x60) == 0) {
    //                     asm_call<0x468490, Thiscall>(mgr, vm);
    //                 }
    //             }
    //         }
    //     }
    //     for (node = *(DWORD*)(mgr + 0xE4); node; node = next) {
    //         next = *(DWORD*)(node + 4);
    //         vm = *(DWORD*)(node + 0);
    //         if (vm) {
    //             vm_layer = *(DWORD*)(vm + 0x18);
    //             if (vm_layer == target_layer) {
    //                 if ((*(BYTE*)(vm + 0x534) & 0x60) == 0) {
    //                     asm_call<0x468490, Thiscall>(mgr, vm);
    //                 }
    //             }
    //         }
    //     }
    //     pCtx->Eax = 1;
    //     pCtx->Esp += 8;
    //     pCtx->Eip = ret_addr;
    // })

    EHOOK_ST(th16_crash_fix, 0x46E6E8, 10, {
        DWORD thiz = pCtx->Edi;
        DWORD next = *(DWORD*)(thiz + 0x57C);
        DWORD prev = *(DWORD*)(thiz + 0x580);

        if (next)
            *(DWORD*)(next + 8) = prev;

        if (prev)
            *(DWORD*)(prev + 4) = next;

        *(DWORD*)(thiz + 0x57C) = 0;
        *(DWORD*)(thiz + 0x580) = 0;

        {
            DWORD mgr;
            int layer;
            DWORD* pp;
            DWORD cur;

            mgr = *(DWORD*)(0x4C0F48);
            for (layer = 0; layer < 43; ++layer) {
                pp = (DWORD*)(mgr + 0x1C701D8 + 0x5FC * layer);
                while (*pp) {
                    cur = *pp;
                    if (cur == thiz) {
                        *pp = *(DWORD*)(thiz + 0x5A8);
                        *(DWORD*)(thiz + 0x5A8) = 0;
                        break;
                    }
                    pp = (DWORD*)(cur + 0x5A8);
                }
            }
        }
    });

    float g_bossMoveDownRange = BOSS_MOVE_DOWN_RANGE_INIT;
    EHOOK_ST(th16_bossmovedown, 0x0041FF49, 5, {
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
                th16_master_disable[i].Setup();
            for (int i = 0; i < 3; i++)
                th16_master_disable[i].Toggle(g_adv_igi_options.disable_master_autoly);
        }
        void FpsInit()
        {
            if ((mOptCtx.vpatch_base = (uintptr_t)GetModuleHandleW(L"openinputlagpatch.dll")) != NULL) {
                OILPInit(mOptCtx);
            } else if (*(uint8_t*)0x4c12c9 == 3) {
                mOptCtx.fps_status = 1;

                DWORD oldProtect;
                VirtualProtect((void*)0x45acc1, 4, PAGE_EXECUTE_READWRITE, &oldProtect);
                *(double**)0x45acc1 = &mOptCtx.fps_dbl;
                VirtualProtect((void*)0x45acc1, 4, oldProtect, &oldProtect);
            } else
                mOptCtx.fps_status = 0;
        }
        void FpsSet()
        {
            if (mOptCtx.fps_status == 3) {
                mOptCtx.oilp_set_game_fps(mOptCtx.fps);
                mOptCtx.oilp_set_replay_skip_fps(mOptCtx.fps_replay_fast);
                mOptCtx.oilp_set_replay_slow_fps(mOptCtx.fps_replay_slow);
            } else if (mOptCtx.fps_status == 1) {
                mOptCtx.fps_dbl = 1.0 / (double)mOptCtx.fps;
            }
        }
        void GameplayInit()
        {
            th16_all_clear_bonus_1.Setup();
            th16_all_clear_bonus_2.Setup();
            th16_all_clear_bonus_3.Setup();
        }
        void GameplaySet()
        {
            th16_all_clear_bonus_1.Toggle(mOptCtx.all_clear_bonus);
            th16_all_clear_bonus_2.Toggle(mOptCtx.all_clear_bonus);
            th16_all_clear_bonus_3.Toggle(mOptCtx.all_clear_bonus);
        }
        void ScoreUncapInit()
        {
            scoreUncapHook.Setup();
        }
        void ScoreUncapSet()
        {
            scoreUncapHook.Toggle(g_adv_igi_options.th16_uncap_score);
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
#ifndef THPRAC_PORTABLE
            GameplayInit();
            ScoreUncapInit();
            ScoreUncapSet();
            th16_crash_fix.Setup();
            if (g_adv_igi_options.th16_fix_crash)
                th16_crash_fix.Toggle(g_adv_igi_options.th16_fix_crash);
            MasterDisableInit();
            th16_bossmovedown.Setup();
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
#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH_BOSS_FORCE_MOVE_DOWN), &forceBossMoveDown);
#else
                if (ImGui::Checkbox(S(TH_BOSS_FORCE_MOVE_DOWN), &forceBossMoveDown)) {
                    th16_bossmovedown.Toggle(forceBossMoveDown);
                }
#endif
                ImGui::SameLine();
                HelpMarker(S(TH_BOSS_FORCE_MOVE_DOWN_DESC));
                ImGui::SameLine();
                ImGui::SetNextItemWidth(180.0f);
                if (ImGui::DragFloat(S(TH_BOSS_FORCE_MOVE_DOWN_RANGE), &g_bossMoveDownRange, 0.002f, 0.0f, 1.0f))
                    g_bossMoveDownRange = std::clamp(g_bossMoveDownRange, 0.0f, 1.0f);

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH18_UNCAP), &g_adv_igi_options.th16_uncap_score);
#else
                if (ImGui::Checkbox(S(TH18_UNCAP), &g_adv_igi_options.th16_uncap_score)) {
                    ScoreUncapSet();
                }
#endif
#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(THPRAC_INGAMEINFO_TH16_CRASH_BUGFIX), &g_adv_igi_options.th16_fix_crash);
#else
                if (ImGui::Checkbox(S(THPRAC_INGAMEINFO_TH16_CRASH_BUGFIX), &g_adv_igi_options.th16_fix_crash)) {
                    th16_crash_fix.Toggle(g_adv_igi_options.th16_fix_crash);
                }
#endif
                ImGui::SameLine();
                HelpMarker(S(THPRAC_INGAMEINFO_TH16_CRASH_BUGFIX_DESC));

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH_DISABLE_MASTER), &g_adv_igi_options.disable_master_autoly);
#else
                if (ImGui::Checkbox(S(TH_DISABLE_MASTER), &g_adv_igi_options.disable_master_autoly)) {
                    for (int i = 0; i < 3; i++)
                        th16_master_disable[i].Toggle(g_adv_igi_options.disable_master_autoly);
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
            InGameReactionTestOpt();
            AboutOpt();
            ImGui::EndChild();
            ImGui::SetWindowFocus();
        }

        adv_opt_ctx mOptCtx;
    };

    void ECLJump(ECLHelper& ecl, unsigned int start, unsigned int dest, int at_frame, int ecl_time = 0)
    {
        ecl.SetPos(start);
        ecl << ecl_time << 0x0018000C << 0x02ff0000 << 0x00000000 << dest - start << at_frame;
    }
    void ECLST6Background(ECLHelper& ecl, int ordinal)
    {
        ecl.SetFile(2);

        ECLJump(ecl, 0x4b4, 0x768, 1);

        ecl.SetPos(0x768);
        switch (ordinal) {
        case 2:
        case 3:
            ecl << 0 << 0x00140154 << 0x01ff0001 << 0 << -9924;

            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9924;

            ecl << 0 << 0x00140154 << 0x01ff0001 << 0 << -9923;

            ecl << 0 << 0x00340141 << 0x06ff0000 << 0
                << 12 << "MapleEnemy3" << '\0'
                << 0 << 0 << 100 << 1000 << 0;

            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9923;

            ecl << 0 << 0x00140276 << 0x01ff0000 << 0 << ordinal - 1;
            break;
        case 4:
        case 5:
            ecl << 0 << 0x00140154 << 0x01ff0001 << 0 << -9924;

            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9924;

            ecl << 0 << 0x00140154 << 0x01ff0001 << 0 << -9923;

            ecl << 0 << 0x00340141 << 0x06ff0000 << 0
                << 12 << "MapleEnemy3" << '\0'
                << 0 << 0 << 100 << 1000 << 0;

            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9923;

            ecl << 0 << 0x00140276 << 0x01ff0000 << 0 << ((ordinal == 4) ? 4 : 3);

            ecl << 0 << 0x00340141 << 0x06ff0000 << 0
                << 12 << "MapleEnemy" << ((ordinal == 4) ? '5' : '4') << '\0'
                << 0 << 0 << 100 << 1000 << 0;

            ecl << 0 << 0x0014002a << 0x01ff0001 << 0 << -9931;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9923;
            break;
        case 1:
        case 6:
            ecl << 0 << 0x00140154 << 0x01ff0001 << 0 << -9924;

            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9924;

            ecl << 0 << 0x00140154 << 0x01ff0001 << 0 << -9923;

            ecl << 0 << 0x00340141 << 0x06ff0000 << 0
                << 12 << "MapleEnemy6" << '\0'
                << 0 << 0 << 100 << 1000 << 0;
            ecl << 0 << 0x00340141 << 0x06ff0000 << 0
                << 12 << "MapleEnemy7" << '\0'
                << 0 << 0 << 100 << 1000 << 0;

            ecl << 0 << 0x0014002a << 0x01ff0001 << 0 << -9931;
            ecl << 0 << 0x0014002b << 0x01ff0001 << 0 << -9923;

            ecl << 0 << 0x00140276 << 0x01ff0000 << 0 << 5;
            break;
        default:
            break;
        }

        ecl << 0 << 0x00140017 << 0x01ff0000 << 0 << 101
            << 0 << 0x0014012e << 0x01ff0000 << 0 << 3;
        ECLJump(ecl, ecl.GetPos(), 0x4dc, 0);
    }
    THPRAC_NOINLINE void THStageWarp(ECLHelper& ecl, int stage, int portion)
    {
        if (stage == 1) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x7c10, 0x7df8, 60, 90); // 0x7f14
                ECLJump(ecl, 0x5070, 0x50a4, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x7c10, 0x7e94, 60, 90);
                ecl << pair{0x60d4, 0};
                break;
            case 4:
                ECLJump(ecl, 0x7c10, 0x7e94, 60, 90);
                ECLJump(ecl, 0x5160, 0x51d0, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 2) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x77c8, 0x79b0, 60, 90);
                ECLJump(ecl, 0x4070, 0x40f8, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x77c8, 0x79b0, 60, 90);
                ECLJump(ecl, 0x4070, 0x412c, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x77c8, 0x79b0, 60, 90);
                ECLJump(ecl, 0x4070, 0x4194, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 3) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x8648, 0x88bc, 60, 90); // 0x8960
                ECLJump(ecl, 0x5248, 0x527c, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x8648, 0x88bc, 60, 90); // 0x8960
                ECLJump(ecl, 0x5248, 0x52b0, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x8648, 0x88bc, 60, 90); // 0x8960
                ECLJump(ecl, 0x5248, 0x5318, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x8648, 0x8960, 60, 90);
                break;
            case 6:
                ECLJump(ecl, 0x8648, 0x8960, 60, 90);
                ECLJump(ecl, 0x536c, 0x539c, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 4) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x9bb0, 0x9e24, 60, 90); // 0x9ec0
                ECLJump(ecl, 0x6244, 0x6278, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x9bb0, 0x9e24, 60, 90); // 0x9ec0
                ECLJump(ecl, 0x6244, 0x62ac, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x9bb0, 0x9ec0, 60, 90);
                break;
            case 5:
                ECLJump(ecl, 0x9bb0, 0x9ec0, 60, 90);
                ECLJump(ecl, 0x6314, 0x6348, 0, 0);
                break;
            case 6:
                if (thPracParam.phase == 1) {
                    ECLJump(ecl, 0x8B28, 0x8648, 0, 0);
                }
                ECLJump(ecl, 0x9bb0, 0x9ec0, 60, 90);
                ECLJump(ecl, 0x6314, 0x63a8, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 5) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x9070, 0x925c, 60, 90); // 0x92f8
                ECLJump(ecl, 0x4a94, 0x4ac8, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x9070, 0x925c, 60, 90); // 0x92f8
                ECLJump(ecl, 0x4a94, 0x4afc, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x9070, 0x925c, 60, 90); // 0x92f8
                ECLJump(ecl, 0x4a94, 0x4b30, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x9070, 0x925c, 60, 90); // 0x92f8
                ECLJump(ecl, 0x4a94, 0x4b64, 0, 0);
                break;
            case 6:
                ECLJump(ecl, 0x9070, 0x92f8, 60, 90);
                ecl << pair{0x7418, 0};
                break;
            case 7:
                ECLJump(ecl, 0x9070, 0x92f8, 60, 90);
                ECLJump(ecl, 0x4bcc, 0x4c00, 0, 0);
                break;
            case 8:
                ECLJump(ecl, 0x9070, 0x92f8, 60, 90);
                ECLJump(ecl, 0x4bcc, 0x4c60, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 6) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x5698, 0x58ac, 60, 90);
                ECLJump(ecl, 0x34c0, 0x34f4, 0, 0);
                ecl << pair{0x3aac, 0};
                break;
            case 3:
                ECLJump(ecl, 0x5698, 0x58ac, 60, 90);
                ECLJump(ecl, 0x34c0, 0x3538, 0, 0);
                break;
            default:
                break;
            }
        } else if (stage == 7) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJump(ecl, 0x988c, 0x9b18, 60, 90); // 0x9c1c
                ECLJump(ecl, 0x614c, 0x6180, 0, 0);
                break;
            case 3:
                ECLJump(ecl, 0x988c, 0x9b18, 60, 90); // 0x9c1c
                ECLJump(ecl, 0x614c, 0x61b4, 0, 0);
                break;
            case 4:
                ECLJump(ecl, 0x988c, 0x9b18, 60, 90); // 0x9c1c
                ECLJump(ecl, 0x614c, 0x61e8, 0, 0);
                break;
            case 5:
                ECLJump(ecl, 0x988c, 0x9c1c, 60, 90);
                break;
            case 6:
                ECLJump(ecl, 0x988c, 0x9c1c, 60, 10);
                ECLJump(ecl, 0x623c, 0x6284, 0, 0);
                break;
            case 7:
                ECLJump(ecl, 0x988c, 0x9c1c, 60, 90);
                ECLJump(ecl, 0x623c, 0x62e0, 0, 0);
                break;
            case 8:
                ECLJump(ecl, 0x988c, 0x9c1c, 60, 90);
                ECLJump(ecl, 0x623c, 0x633c, 0, 0);
                break;
            default:
                break;
            }
        }
    }
    THPRAC_NOINLINE void THPatch(ECLHelper& ecl, th_sections_t section)
    {
        switch (section) {
        case THPrac::TH16::TH16_ST1_MID1:
            ECLJump(ecl, 0x7be8, 0x7e50, 60);
            break;
        case THPrac::TH16::TH16_ST1_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x7be8, 0x7f00, 60);
            else
                ECLJump(ecl, 0x7be8, 0x7f14, 60);
            break;
        case THPrac::TH16::TH16_ST1_BOSS2:
            ECLJump(ecl, 0x7be8, 0x7f14, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x3cc, 0x4b4, 1); // Utilize Spell Practice Jump
            ecl << pair{0x4c4, 1700}; // Set Health
            ecl << pair{0x4e4, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x1ba8, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST1_BOSS3:
            ECLJump(ecl, 0x7be8, 0x7f14, 60);
            ecl.SetFile(2);
            ecl << pair{0x604, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0x1044, (int16_t)0} << pair{0x1174, (int16_t)0}; // Disable Item Drops & SE
            break;
        case THPrac::TH16::TH16_ST1_BOSS4:
            ECLJump(ecl, 0x7be8, 0x7f14, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x3cc, 0x4b4, 1); // Utilize Spell Practice Jump
            ecl << pair{0x4c4, 1700}; // Set Health
            ecl << pair{0x4e4, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x2778, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST2_MID1:
            ECLJump(ecl, 0x77c8, 0x7a34, 60);
            break;
        case THPrac::TH16::TH16_ST2_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x77c8, 0x7a74, 60);
            else {
                ECLJump(ecl, 0x77c8, 0x7a88, 60);
                ecl.SetFile(2);
                ECLJump(ecl, 0x144, 0x4a88, 0);
                ECLJump(ecl, 0x4d50, 0x360, 1);
            }
            break;
        case THPrac::TH16::TH16_ST2_BOSS2:
            ECLJump(ecl, 0x77c8, 0x7a88, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x144, 0x4a88, 0);
            ECLJump(ecl, 0x4d50, 0x360, 1);

            ECLJump(ecl, 0x360, 0x448, 1); // Utilize Spell Practice Jump
            ecl << pair{0x458, 2100}; // Set Health
            ecl << pair{0x478, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x1bc4, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST2_BOSS3:
            ECLJump(ecl, 0x77c8, 0x7a88, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x144, 0x4a88, 0);
            ECLJump(ecl, 0x4d50, 0x360, 1);

            ecl << pair{0x67c, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0xe28, (int16_t)0} << pair{0xf74, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x10ec, 59} << pair{0x1138, 0} << pair{0xd5c, 60}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST2_BOSS4:
            ECLJump(ecl, 0x77c8, 0x7a88, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x144, 0x4a88, 0);
            ECLJump(ecl, 0x4d50, 0x360, 1);

            ECLJump(ecl, 0x360, 0x448, 1); // Utilize Spell Practice Jump
            ecl << pair{0x458, 2200}; // Set Health
            ecl << pair{0x478, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x2b70, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST2_BOSS5:
            ECLJump(ecl, 0x77c8, 0x7a88, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x144, 0x4a88, 0);
            ECLJump(ecl, 0x4d50, 0x360, 1);

            ECLJump(ecl, 0x360, 0x448, 1); // Utilize Spell Practice Jump
            ecl << pair{0x458, 3000}; // Set Health
            ecl << pair{0x478, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x3b50, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST3_MID1:
            ECLJump(ecl, 0x8648, 0x891c, 60);
            break;
        case THPrac::TH16::TH16_ST3_MID2:
            ECLJump(ecl, 0x8648, 0x891c, 60);
            ecl.SetFile(3);
            ECLJump(ecl, 0x268, 0x2b8, 0);
            ECLJump(ecl, 0x4b8, 0x508, 0);
            ECLJump(ecl, 0x51c, 0x5b4, 0);
            ecl << pair{0xdfc, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST3_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x8648, 0x89cc, 60);
            else
                ECLJump(ecl, 0x8648, 0x89e0, 60);
            break;
        case THPrac::TH16::TH16_ST3_BOSS2:
            ECLJump(ecl, 0x8648, 0x89e0, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x448, 0x530, 1); // Utilize Spell Practice Jump
            ecl << pair{0x540, 2000}; // Set Health
            ecl << pair{0x560, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x2638, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST3_BOSS3:
            ECLJump(ecl, 0x8648, 0x89e0, 60);
            ecl.SetFile(2);
            ecl << pair{0x764, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0x10a8, (int16_t)0} << pair{0x11d8, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x1398, 0} << pair{0xfdc, 60}; // Change Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST3_BOSS4:
            ECLJump(ecl, 0x8648, 0x89e0, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x448, 0x530, 1); // Utilize Spell Practice Jump
            ecl << pair{0x540, 2100}; // Set Health
            ecl << pair{0x560, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x3138, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST3_BOSS5:
            ECLJump(ecl, 0x8648, 0x89e0, 60);
            ecl.SetFile(2);
            ecl << pair{0x764, (int8_t)0x33}; // Change Nonspell
            ecl << pair{0x1c14, (int16_t)0} << pair{0x1d44, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x1f18, 0} << pair{0x1ebc, 60}; // Change Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST3_BOSS6:
            ECLJump(ecl, 0x8648, 0x89e0, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x448, 0x530, 1); // Utilize Spell Practice Jump
            ecl << pair{0x540, 1700}; // Set Health
            ecl << pair{0x560, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x44a4, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST4_MID1:
            ECLJump(ecl, 0x9bb0, 0x9e7c, 60);
            break;
        case THPrac::TH16::TH16_ST4_MID2:
            ECLJump(ecl, 0x9bb0, 0x9ec0, 60);
            ECLJump(ecl, 0x6314, 0x6368, 0);
            ecl << pair{0x6378, 60};
            break;
        case THPrac::TH16::TH16_ST4_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x9bb0, 0x9f70, 60);
            else
                ECLJump(ecl, 0x9bb0, 0x9f84, 60);
            break;
        case THPrac::TH16::TH16_ST4_BOSS2:
            ECLJump(ecl, 0x9bb0, 0x9f84, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x454, 0x53c, 1); // Utilize Spell Practice Jump
            ecl << pair{0x54c, 2300}; // Set Health
            ecl << pair{0x56c, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x252c, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST4_BOSS3:
            ECLJump(ecl, 0x9bb0, 0x9f84, 60);
            ecl.SetFile(2);
            ecl << pair{0x770, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0x1014, (int16_t)0} << pair{0x1144, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x1304, 0} << pair{0xf48, 60}; // Change Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST4_BOSS4:
            ECLJump(ecl, 0x9bb0, 0x9f84, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x454, 0x53c, 1); // Utilize Spell Practice Jump
            ecl << pair{0x54c, 2200}; // Set Health
            ecl << pair{0x56c, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x314c, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST4_BOSS5:
            ECLJump(ecl, 0x9bb0, 0x9f84, 60);
            ecl.SetFile(2);
            ecl << pair{0x770, (int8_t)0x33}; // Change Nonspell
            ecl << pair{0x19a8, (int16_t)0} << pair{0x1ad8, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x1cac, 0} << pair{0x1c50, 60}; // Change Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST4_BOSS6:
            ECLJump(ecl, 0x9bb0, 0x9f84, 60);
            ecl.SetFile(2);
            ECLJump(ecl, 0x454, 0x53c, 1); // Utilize Spell Practice Jump
            ecl << pair{0x54c, 2300}; // Set Health
            ecl << pair{0x56c, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x4698, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST5_MID1:
            ECLJump(ecl, 0x9070, 0x92b4, 60);
            break;
        case THPrac::TH16::TH16_ST5_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x9070, 0x9364, 60);
            else {
                ECLJump(ecl, 0x9070, 0x9378, 60);
                ecl << pair{0x93ac, (int16_t)0};
                ecl.SetFile(3);
                ecl << pair{0x4bc, 64.0f}; // BossA Pos
                ecl << pair{0x648, (int16_t)0}; // BossA Move
            }
            break;
        case THPrac::TH16::TH16_ST5_BOSS2A:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ECLJump(ecl, 0x700, 0x7e8, 2); // Utilize Spell Practice Jump
            ecl << pair{0x7f8, 2000}; // Set Health
            ecl << pair{0x818, (int8_t)0x31}; // Set Spell Ordinal
            ECLJump(ecl, 0x6d38, 0x70f8, 1); // Utilize Wait Loop
            ecl << pair{0x7230, (int16_t)0} << pair{0x8d18, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST5_BOSS2B:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ECLJump(ecl, 0x6d38, 0x6e20, 1); // Utilize Spell Practice Jump
            ecl << pair{0x6e30, 2000}; // Set Health
            ecl << pair{0x6e50, (int8_t)0x31}; // Set Spell Ordinal
            ECLJump(ecl, 0x700, 0xae0, 2); // Utilize Wait Loop
            ecl << pair{0x7b04, (int16_t)0} << pair{0x8d18, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST5_BOSS3:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ecl << pair{0xb58, (int8_t)0x32}; // Change Nonspell
            ECLJump(ecl, 0x6d38, 0x70f8, 1); // Utilize Wait Loop

            // Boss A
            ecl << pair(0x4bc, -64.0f) << pair{0x4c0, 128.0f}; // Spawn Pos
            ecl << pair{0x22f0, (int16_t)0} << pair{0x3dfc, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x3fc4, (int16_t)0} << pair{0x4000, 0} << pair{0x3cd8, 0}; // Void Move, Change Wait Time & Inv. Time

            // Boss B
            ecl << pair{0x6b24, 64.0f} << pair{0x6b28, 128.0f}; // Spawn Pos
            ecl << pair{0x2eb0, (int16_t)0}; // Disable SE
            ecl << pair{0x3078, (int16_t)0} << pair{0x30b4, 0} << pair{0x2d8c, 0}; // Void Move, Change Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST5_BOSS4A:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ECLJump(ecl, 0x700, 0x7e8, 2); // Utilize Spell Practice Jump
            ecl << pair{0x7f8, 2000}; // Set Health
            ecl << pair{0x818, (int8_t)0x32}; // Set Spell Ordinal
            ECLJump(ecl, 0x6d38, 0x70f8, 1); // Utilize Wait Loop
            ecl << pair{0x9a94, (int16_t)0} << pair{0x8d18, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST5_BOSS4B:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ECLJump(ecl, 0x6d38, 0x6e20, 1); // Utilize Spell Practice Jump
            ecl << pair{0x6e30, 2000}; // Set Health
            ecl << pair{0x6e50, (int8_t)0x32}; // Set Spell Ordinal
            ECLJump(ecl, 0x700, 0xae0, 2); // Utilize Wait Loop
            ecl << pair{0xa0b4, (int16_t)0} << pair{0x8d18, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST5_BOSS5:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ecl << pair{0xb58, (int8_t)0x33}; // Change Nonspell
            ECLJump(ecl, 0x6d38, 0x70f8, 1); // Utilize Wait Loop

            // Boss A
            ecl << pair{0x668, (int16_t)0}; // Disable 504
            ecl << pair{0x4bc, 0.0f} << pair{0x4c0, 144.0f}; // Spawn Pos
            ecl << pair{0x42d0, (int16_t)0} << pair{0x5d9c, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x5f64, (int16_t)0} << pair{0x5fa0, 0} << pair{0x5c78, 0}; // Void Move, Change Wait Time & Inv. Time

            // Boss B
            ecl << pair{0x6cb0, (int16_t)0}; // Disable 504
            ecl << pair{0x6b24, 0.0f} << pair{0x6b28, 64.0f}; // Spawn Pos
            ecl << pair{0x4e40, (int16_t)0}; // Disable SE
            ecl << pair{0x5008, (int16_t)0} << pair{0x5044, 0} << pair{0x4d1c, 0}; // Void Move, Change Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST5_BOSS6:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ECLJump(ecl, 0x700, 0x7e8, 2); // Utilize Spell Practice Jump
            ecl << pair{0x7f8, 2300}; // Set Health
            ecl << pair{0x818, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0xbb38, (int16_t)0}; // Disable Item Drops

            ECLJump(ecl, 0x6d38, 0x6e20, 1); // Utilize Spell Practice Jump
            ecl << pair{0x6e30, 2300}; // Set Health
            ECLJump(ecl, 0x6e34, 0x70f8, 1); // Utilize Wait Loop
            ecl << pair{0xbd00, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST5_BOSS7:
            ECLJump(ecl, 0x9070, 0x9378, 60);
            ecl << pair{0x93ac, (int16_t)0};
            ecl.SetFile(3);
            ecl << pair{0x4bc, 64.0f}; // BossA Pos
            ecl << pair{0x648, (int16_t)0}; // BossA Move

            ECLJump(ecl, 0x700, 0x7e8, 2); // Utilize Spell Practice Jump
            ecl << pair{0x7f8, 3000}; // Set Health
            ecl << pair{0x818, (int8_t)0x34}; // Set Spell Ordinal
            ecl << pair{0x6230, (int16_t)0}; // Disable Item Drops

            ECLJump(ecl, 0x6d38, 0x6e20, 1); // Utilize Spell Practice Jump
            ecl << pair{0x6e30, 3000}; // Set Health
            ecl << pair{0x6e50, (int8_t)0x34}; // Set Spell Ordinal
            ecl << pair{0x636c, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST6_BOSS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x56c0, 0x592c, 60);
            else
                ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 1);
            break;
        case THPrac::TH16::TH16_ST6_BOSS2:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 1);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 2400}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x4bd8, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST6_BOSS3:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 2);
            ecl << pair{0xef4, 0x32}; // Nonspell Ordinal
            ecl << pair{0x17b8, 0}; // Invincible time
            ECLJump(ecl, 0x1860, 0x1920, 0); // Skip Background change
            ecl << pair{0x1964, (int16_t)0} << pair{0x1a94, (int16_t)0}; // Void Item Drop & SE
            ECLJump(ecl, 0x1c08, 0x1c58, 0); // Skip Wait & SE
            break;
        case THPrac::TH16::TH16_ST6_BOSS4:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 2);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 2400}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x59b0, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST6_BOSS5:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 3);
            ecl << pair{0xef4, 0x33}; // Nonspell Ordinal
            ecl << pair{0x2140, 0}; // Invincible time
            ECLJump(ecl, 0x21e8, 0x22c0, 0); // Skip Background change
            ecl << pair{0x22ec, (int16_t)0} << pair{0x241c, (int16_t)0}; // Void Item Drop & SE
            ECLJump(ecl, 0x2590, 0x25e0, 0); // Skip Wait & SE
            break;
        case THPrac::TH16::TH16_ST6_BOSS6:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 3);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 2500}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x6d1c, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST6_BOSS7:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 4);
            ecl << pair{0xef4, 0x34}; // Nonspell Ordinal
            ecl << pair{0x2b4c, 0}; // Invincible time
            ECLJump(ecl, 0x2bf4, 0x2d10, 0); // Skip Background change
            ecl << pair{0x2d54, (int16_t)0} << pair{0x2e84, (int16_t)0}; // Void Item Drop & SE
            ECLJump(ecl, 0x2ff8, 0x3048, 0); // Skip Wait & SE
            break;
        case THPrac::TH16::TH16_ST6_BOSS8:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 4);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 3000}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x34}; // Set Spell Ordinal
            ecl << pair{0x7dbc, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST6_BOSS9:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 5);
            ecl << pair{0xef4, 0x35}; // Nonspell Ordinal
            ecl << pair{0x3608, 0}; // Invincible time
            ECLJump(ecl, 0x36b0, 0x37cc, 0); // Skip Background change
            ecl << pair{0x3810, (int16_t)0} << pair{0x3940, (int16_t)0}; // Void Item Drop & SE
            ECLJump(ecl, 0x3ab4, 0x3b04, 0); // Skip Wait & SE
            break;
        case THPrac::TH16::TH16_ST6_BOSS10:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 5);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 4200}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x35}; // Set Spell Ordinal
            ecl << pair{0x8a68, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST6_SPRING_FINAL:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 6);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 5000}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x36}; // Set Spell Ordinal
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xe98, 3500}; // Set Health
                ecl << pair{0xa6ec, (int16_t)0}; // Speed Up
                ecl << pair{0xa208, (int16_t)0};
                ecl << pair{0xa00c, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xe98, 2500}; // Set Health
                ecl << pair{0xa6ec, (int16_t)0}; // Speed Up
                ecl << pair{0xa208, (int16_t)0};
                ecl << pair{0xa340, (int16_t)0};
                ecl << pair{0xa00c, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xe98, 1500}; // Set Health
                ecl << pair{0xa6ec, (int16_t)0}; // Speed Up
                ecl << pair{0xa208, (int16_t)0};
                ecl << pair{0xa340, (int16_t)0};
                ecl << pair{0xa4b4, (int16_t)0};
                ecl << pair{0xa00c, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case THPrac::TH16::TH16_ST6_SUMMER_FINAL:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 6);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 5000}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x37}; // Set Spell Ordinal
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xe98, 3500}; // Set Health
                ecl << pair{0xc99c, (int16_t)0}; // Speed Up 1
                ecl << pair{0xd774, (int16_t)0}; // Speed Up 2
                ecl << pair{0xc4e0, (int16_t)0};
                ecl << pair{0xc2e4, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xe98, 2500}; // Set Health
                ecl << pair{0xc99c, (int16_t)0}; // Speed Up 1
                ecl << pair{0xd774, (int16_t)0}; // Speed Up 2
                ecl << pair{0xc4e0, (int16_t)0};
                ecl << pair{0xc618, (int16_t)0};
                ecl << pair{0xc2e4, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xe98, 1500}; // Set Health
                ecl << pair{0xc99c, (int16_t)0}; // Speed Up 1
                ecl << pair{0xd774, (int16_t)0}; // Speed Up 2
                ecl << pair{0xc4e0, (int16_t)0};
                ecl << pair{0xc618, (int16_t)0};
                ecl << pair{0xc78c, (int16_t)0};
                ecl << pair{0xc2e4, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case THPrac::TH16::TH16_ST6_AUTUMN_FINAL:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 6);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 3200}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x38}; // Set Spell Ordinal
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xdc48, 2400}; // Set Health
                ecl << pair{0xe6ac, (int16_t)0}; // Speed Up 1
                ecl << pair{0xf4ec, (int16_t)0}; // Speed Up 2
                ecl << pair{0xe6fc, (int16_t)0}; // Speed Up 3
                ecl << pair{0xe1f0, (int16_t)0};
                ecl << pair{0xdff4, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xdc48, 1600}; // Set Health
                ecl << pair{0xe6ac, (int16_t)0}; // Speed Up 1
                ecl << pair{0xf4ec, (int16_t)0}; // Speed Up 2
                ecl << pair{0xe6fc, (int16_t)0}; // Speed Up 3
                ecl << pair{0xe1f0, (int16_t)0};
                ecl << pair{0xe328, (int16_t)0};
                ecl << pair{0xdff4, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xdc48, 800}; // Set Health
                ecl << pair{0xe6ac, (int16_t)0}; // Speed Up 1
                ecl << pair{0xf4ec, (int16_t)0}; // Speed Up 2
                ecl << pair{0xe6fc, (int16_t)0}; // Speed Up 3
                ecl << pair{0xe1f0, (int16_t)0};
                ecl << pair{0xe328, (int16_t)0};
                ecl << pair{0xe49c, (int16_t)0};
                ecl << pair{0xdff4, (int16_t)0}; // Disable Anm
                break;
            case 4:
                ecl << pair { 0xe088, (int16_t)542 };
                break;
            default:
                break;
            }
            break;
        case THPrac::TH16::TH16_ST6_WINTER_FINAL:
            ECLJump(ecl, 0x56c0, 0x5940, 60);
            ecl.SetFile(2);
            ECLST6Background(ecl, 6);
            ECLJump(ecl, 0x680, 0xe88, 1); // Utilize Spell Practice Jump
            ecl << pair{0xe98, 5300}; // Set Health
            ecl << pair{0xeb8, (int8_t)0x39}; // Set Spell Ordinal
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xfa40, 3700}; // Set Health
                ecl << pair{0x104a4, (int16_t)0}; // Speed Up 1
                ecl << pair{0x11764, (int16_t)0}; // Speed Up 2
                ecl << pair{0xffe8, (int16_t)0};
                ecl << pair{0xfdec, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xfa40, 2600}; // Set Health
                ecl << pair{0x104a4, (int16_t)0}; // Speed Up 1
                ecl << pair{0x11764, (int16_t)0}; // Speed Up 2
                ecl << pair{0xffe8, (int16_t)0};
                ecl << pair{0x10120, (int16_t)0};
                ecl << pair{0xfdec, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xfa40, 1500}; // Set Health
                ecl << pair{0x104a4, (int16_t)0}; // Speed Up 1
                ecl << pair{0x11764, (int16_t)0}; // Speed Up 2
                ecl << pair{0xffe8, (int16_t)0};
                ecl << pair{0x10120, (int16_t)0};
                ecl << pair{0x10294, (int16_t)0};
                ecl << pair{0xfdec, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case THPrac::TH16::TH16_ST7_MID1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x988c, 0x9b4c, 60);
            else {
                ECLJump(ecl, 0x988c, 0x9b84, 60);

                // Boss A
                ecl.SetFile(2);
                ECLJump(ecl, 0x1f0, 0x720, 0);
                ecl.SetPos(0x720);
                ecl << 0 << 0x00140203 << 0x01ff0000 << 0 << 101;
                ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0
                    << 0 << 0x0014002b << 0x01ff0001 << 0 << -9949;
                ECLJump(ecl, ecl.GetPos(), 0x218, 0);
                ECLJump(ecl, 0x458, 0x4a8, 0);
                ECLJump(ecl, 0x4bc, 0x50c, 0);

                // Boss B
                ecl.SetFile(3);
                ECLJump(ecl, 0x7e0, 0xc40, 0);
                ecl.SetPos(0xc40);
                ecl << 0 << 0x00140203 << 0x01ff0000 << 0 << 101;
                ecl << 0 << 0x0014002a << 0x01ff0001 << 0 << -9914
                    << 0 << 0x0014002b << 0x01ff0001 << 0 << -9925;
                ECLJump(ecl, ecl.GetPos(), 0x808, 0);
                ECLJump(ecl, 0x978, 0x9c8, 0);
                ECLJump(ecl, 0x9dc, 0xa2c, 0);
            }
            break;
        case THPrac::TH16::TH16_ST7_MID2:
            ECLJump(ecl, 0x988c, 0x9b84, 60);

            // Boss A
            ecl.SetFile(2);
            ECLJump(ecl, 0x1f0, 0x720, 0);
            ecl.SetPos(0x720);
            ecl << 0 << 0x00140203 << 0x01ff0000 << 0 << 101;
            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0
                << 0 << 0x0014002b << 0x01ff0001 << 0 << -9949;
            ECLJump(ecl, ecl.GetPos(), 0x218, 0);
            ECLJump(ecl, 0x458, 0x4a8, 0);
            ECLJump(ecl, 0x4bc, 0x5a8, 0);

            // Boss B
            ecl.SetFile(3);
            ECLJump(ecl, 0x7e0, 0xc40, 0);
            ecl.SetPos(0xc40);
            ecl << 0 << 0x00140203 << 0x01ff0000 << 0 << 101;
            ecl << 0 << 0x0014002a << 0x01ff0001 << 0 << -9914
                << 0 << 0x0014002b << 0x01ff0001 << 0 << -9925;
            ECLJump(ecl, ecl.GetPos(), 0x808, 0);
            ECLJump(ecl, 0x978, 0x9c8, 0);
            ECLJump(ecl, 0x9dc, 0xac8, 0);
            break;
        case THPrac::TH16::TH16_ST7_MID3:
            ECLJump(ecl, 0x988c, 0x9b84, 60);

            // Boss A
            ecl.SetFile(2);
            ECLJump(ecl, 0x1f0, 0x720, 0);
            ecl.SetPos(0x720);
            ecl << 0 << 0x00140203 << 0x01ff0000 << 0 << 101;
            ecl << 0 << 0x0014002a << 0x01ff0000 << 0 << 0
                << 0 << 0x0014002b << 0x01ff0001 << 0 << -9949;
            ECLJump(ecl, ecl.GetPos(), 0x218, 0);
            ECLJump(ecl, 0x458, 0x4a8, 0);
            ECLJump(ecl, 0x4bc, 0x644, 0);

            // Boss B
            ecl.SetFile(3);
            ECLJump(ecl, 0x7e0, 0xc40, 0);
            ecl.SetPos(0xc40);
            ecl << 0 << 0x00140203 << 0x01ff0000 << 0 << 101;
            ecl << 0 << 0x0014002a << 0x01ff0001 << 0 << -9914
                << 0 << 0x0014002b << 0x01ff0001 << 0 << -9925;
            ECLJump(ecl, ecl.GetPos(), 0x808, 0);
            ECLJump(ecl, 0x978, 0x9c8, 0);
            ECLJump(ecl, 0x9dc, 0xb64, 0);
            break;
        case THPrac::TH16::TH16_ST7_END_NS1:
            if (thPracParam.dlg)
                ECLJump(ecl, 0x988c, 0x9c88, 60);
            else
                ECLJump(ecl, 0x988c, 0x9c9c, 60);
            break;
        case THPrac::TH16::TH16_ST7_END_S1:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 3000}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x31}; // Set Spell Ordinal
            ecl << pair{0x5958, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS2:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x32}; // Change Nonspell
            ecl << pair{0x19bc, (int16_t)0} << pair{0x1aec, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x1c80, 59} << pair{0x1ca0, 0} << pair{0x18e4, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST7_END_S2:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 2000}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x32}; // Set Spell Ordinal
            ecl << pair{0x78b8, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS3:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x33}; // Change Nonspell
            ecl << pair{0x21cc, (int16_t)0} << pair{0x22fc, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x2490, 59} << pair{0x24b0, 0} << pair{0x20f4, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST7_END_S3:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 3500}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x33}; // Set Spell Ordinal
            ecl << pair{0x88e4, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS4:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x34}; // Change Nonspell
            ecl << pair{0x29dc, (int16_t)0} << pair{0x2b0c, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x2ca0, 59} << pair{0x2cd0, 0} << pair{0x2904, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST7_END_S4:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 2700}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x34}; // Set Spell Ordinal
            ecl << pair{0x9450, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS5:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x35}; // Change Nonspell
            ecl << pair{0x31fc, (int16_t)0} << pair{0x332c, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x34e8, 0} << pair{0x3124, 0}; // Change Wait Time & Inv. Time
            ecl << pair{0x49c, 0.0f} << pair{0x4a0, 356.0f}; // Boss Pos
            break;
        case THPrac::TH16::TH16_ST7_END_S5:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 2000}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x35}; // Set Spell Ordinal
            ecl << pair{0x9ecc, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS6:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x36}; // Change Nonspell
            ecl << pair{0x3d94, (int16_t)0} << pair{0x3ec4, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x4058, 59} << pair{0x4088, 0} << pair{0x3cbc, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST7_END_S6:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 3000}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x36}; // Set Spell Ordinal
            ecl << pair{0xaaec, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS7:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x37}; // Change Nonspell
            ecl << pair{0x45b4, (int16_t)0} << pair{0x46e4, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x4878, 59} << pair{0x48a8, 0} << pair{0x44dc, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST7_END_S7:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 3000}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x37}; // Set Spell Ordinal
            ecl << pair{0xb384, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_NS8:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);
            ecl << pair{0xf58, (int8_t)0x38}; // Change Nonspell
            ecl << pair{0x4dd4, (int16_t)0} << pair{0x4f04, (int16_t)0}; // Disable Item Drops & SE
            ecl << pair{0x5098, 59} << pair{0x50c8, 0} << pair{0x4cfc, 0}; // Change Move Time, Wait Time & Inv. Time
            break;
        case THPrac::TH16::TH16_ST7_END_S8:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 2400}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x38}; // Set Spell Ordinal
            ecl << pair{0xbdb8, (int16_t)0}; // Disable Item Drops
            break;
        case THPrac::TH16::TH16_ST7_END_S9:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 3000}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x39}; // Set Spell Ordinal
            ecl << pair{0x55f4, (int16_t)0}; // Disable Item Drops
            ecl << pair{0x49c, 0.0f} << pair{0x4a0, 416.0f}; // Boss Pos
            ECLJump(ecl, 0x62c, 0x6d8, 0); // Skip 503(3)
            ECLJump(ecl, 0x794, 0x84c, 3); // Skip 504
            break;
        case THPrac::TH16::TH16_ST7_END_S10:
            ECLJump(ecl, 0x988c, 0x9c9c, 60);
            ecl.SetFile(4);

            ECLJump(ecl, 0x8d0, 0x970, 3); // Utilize Spell Practice Jump
            ecl << pair{0x980, 5500}; // Set Health
            ecl << pair{0x9a0, (int8_t)0x31};
            ecl << pair{0x9a1, (int8_t)0x30}; // Set Spell Ordinal
            ecl << pair{0x49c, 0.0f} << pair{0x4a0, 416.0f}; // Boss Pos
            ECLJump(ecl, 0x794, 0x84c, 3); // Skip 504

            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0x980, 4000};
                ECLJump(ecl, 0x6270, 0x62cc, 90);
                break;
            case 2:
                ecl << pair{0x980, 2500};
                ECLJump(ecl, 0x6270, 0x62cc, 90);
                ECLJump(ecl, 0x62f0, 0x634c, 90);
                break;
            case 3:
                ecl << pair{0x980, 1000};
                ECLJump(ecl, 0x6270, 0x62cc, 90);
                ECLJump(ecl, 0x62f0, 0x634c, 90);
                ECLJump(ecl, 0x6370, 0x63cc, 90);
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
        uint32_t spell_id = *(int32_t*)(0x4a57c8);
#endif
        switch (spell_id) {
        case 90:
        case 91:
        case 92:
        case 93:
            ecl.SetFile(2);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xbec, 3500}; // Set Health
                ecl << pair{0xa6ec, (int16_t)0}; // Speed Up
                ecl << pair{0xa208, (int16_t)0};
                ecl << pair{0xa00c, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xbec, 2500}; // Set Health
                ecl << pair{0xa6ec, (int16_t)0}; // Speed Up
                ecl << pair{0xa208, (int16_t)0};
                ecl << pair{0xa340, (int16_t)0};
                ecl << pair{0xa00c, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xbec, 1500}; // Set Health
                ecl << pair{0xa6ec, (int16_t)0}; // Speed Up
                ecl << pair{0xa208, (int16_t)0};
                ecl << pair{0xa340, (int16_t)0};
                ecl << pair{0xa4b4, (int16_t)0};
                ecl << pair{0xa00c, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case 94:
        case 95:
        case 96:
        case 97:
            ecl.SetFile(2);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xcd0, 3500}; // Set Health
                ecl << pair{0xc99c, (int16_t)0}; // Speed Up 1
                ecl << pair{0xd774, (int16_t)0}; // Speed Up 2
                ecl << pair{0xc4e0, (int16_t)0};
                ecl << pair{0xc2e4, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xcd0, 2500}; // Set Health
                ecl << pair{0xc99c, (int16_t)0}; // Speed Up 1
                ecl << pair{0xd774, (int16_t)0}; // Speed Up 2
                ecl << pair{0xc4e0, (int16_t)0};
                ecl << pair{0xc618, (int16_t)0};
                ecl << pair{0xc2e4, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xcd0, 1500}; // Set Health
                ecl << pair{0xc99c, (int16_t)0}; // Speed Up 1
                ecl << pair{0xd774, (int16_t)0}; // Speed Up 2
                ecl << pair{0xc4e0, (int16_t)0};
                ecl << pair{0xc618, (int16_t)0};
                ecl << pair{0xc78c, (int16_t)0};
                ecl << pair{0xc2e4, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case 98:
        case 99:
        case 100:
        case 101:
            ecl.SetFile(2);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xdc48, 2400}; // Set Health
                ecl << pair{0xe6ac, (int16_t)0}; // Speed Up 1
                ecl << pair{0xf4ec, (int16_t)0}; // Speed Up 2
                ecl << pair{0xe6fc, (int16_t)0}; // Speed Up 3
                ecl << pair{0xe1f0, (int16_t)0};
                ecl << pair{0xdff4, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xdc48, 1600}; // Set Health
                ecl << pair{0xe6ac, (int16_t)0}; // Speed Up 1
                ecl << pair{0xf4ec, (int16_t)0}; // Speed Up 2
                ecl << pair{0xe6fc, (int16_t)0}; // Speed Up 3
                ecl << pair{0xe1f0, (int16_t)0};
                ecl << pair{0xe328, (int16_t)0};
                ecl << pair{0xdff4, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xdc48, 800}; // Set Health
                ecl << pair{0xe6ac, (int16_t)0}; // Speed Up 1
                ecl << pair{0xf4ec, (int16_t)0}; // Speed Up 2
                ecl << pair{0xe6fc, (int16_t)0}; // Speed Up 3
                ecl << pair{0xe1f0, (int16_t)0};
                ecl << pair{0xe328, (int16_t)0};
                ecl << pair{0xe49c, (int16_t)0};
                ecl << pair{0xdff4, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case 102:
        case 103:
        case 104:
        case 105:
            ecl.SetFile(2);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xfa40, 3700}; // Set Health
                ecl << pair{0x104a4, (int16_t)0}; // Speed Up 1
                ecl << pair{0x11764, (int16_t)0}; // Speed Up 2
                ecl << pair{0xffe8, (int16_t)0};
                ecl << pair{0xfdec, (int16_t)0}; // Disable Anm
                break;
            case 2:
                ecl << pair{0xfa40, 2600}; // Set Health
                ecl << pair{0x104a4, (int16_t)0}; // Speed Up 1
                ecl << pair{0x11764, (int16_t)0}; // Speed Up 2
                ecl << pair{0xffe8, (int16_t)0};
                ecl << pair{0x10120, (int16_t)0};
                ecl << pair{0xfdec, (int16_t)0}; // Disable Anm
                break;
            case 3:
                ecl << pair{0xfa40, 1500}; // Set Health
                ecl << pair{0x104a4, (int16_t)0}; // Speed Up 1
                ecl << pair{0x11764, (int16_t)0}; // Speed Up 2
                ecl << pair{0xffe8, (int16_t)0};
                ecl << pair{0x10120, (int16_t)0};
                ecl << pair{0x10294, (int16_t)0};
                ecl << pair{0xfdec, (int16_t)0}; // Disable Anm
                break;
            default:
                break;
            }
            break;
        case 118:
            ecl.SetFile(4);
            switch (thPracParam.phase) {
            case 1:
                ecl << pair{0xefc, 4000};
                ECLJump(ecl, 0x6270, 0x62cc, 90);
                break;
            case 2:
                ecl << pair{0xefc, 2500};
                ECLJump(ecl, 0x6270, 0x62cc, 90);
                ECLJump(ecl, 0x62f0, 0x634c, 90);
                break;
            case 3:
                ecl << pair{0xefc, 1000};
                ECLJump(ecl, 0x6270, 0x62cc, 90);
                ECLJump(ecl, 0x62f0, 0x634c, 90);
                ECLJump(ecl, 0x6370, 0x63cc, 90);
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
        ecl.SetBaseAddr((void*)GetMemAddr(0x4a6dc0, 0x17c, 0xC));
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

    unsigned char th16_spbugfix_ecl1[448] = {
        0x00, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x14, 0x00, 0x01, 0x00, 0xFF, 0x01,
        0x00, 0x00, 0x00, 0x00, 0x3D, 0xD9, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
        0x2A, 0x00, 0x14, 0x00, 0x00, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3D, 0x00, 0x10, 0x00,
        0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x0D, 0x00, 0x18, 0x00, 0x00, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00,
        0x68, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x2A, 0x00, 0x14, 0x00, 0x01, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x46, 0xD9, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x14, 0x00,
        0x01, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x3B, 0xD9, 0xFF, 0xFF,
        0x00, 0x00, 0x00, 0x00, 0x3B, 0x00, 0x10, 0x00, 0x00, 0x00, 0xFF, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0D, 0x00, 0x18, 0x00,
        0x00, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00, 0x7C, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x14, 0x00,
        0x00, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x2B, 0x00, 0x14, 0x00, 0x01, 0x00, 0xFF, 0x01,
        0x00, 0x00, 0x00, 0x00, 0x3D, 0xD9, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
        0x20, 0x03, 0x24, 0x00, 0x01, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00,
        0x3A, 0xD9, 0xFF, 0xFF, 0x0C, 0x00, 0x00, 0x00, 0x42, 0x6F, 0x73, 0x73,
        0x45, 0x73, 0x63, 0x61, 0x70, 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x0C, 0x00, 0x18, 0x00, 0x00, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00,
        0xB4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x2A, 0x00, 0x14, 0x00, 0x01, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00,
        0x46, 0xD9, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x14, 0x00,
        0x01, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x3A, 0xD9, 0xFF, 0xFF,
        0x00, 0x00, 0x00, 0x00, 0x3B, 0x00, 0x10, 0x00, 0x00, 0x00, 0xFF, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0D, 0x00, 0x18, 0x00,
        0x00, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00, 0x64, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x14, 0x00,
        0x00, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x2B, 0x00, 0x14, 0x00, 0x01, 0x00, 0xFF, 0x01,
        0x00, 0x00, 0x00, 0x00, 0x3D, 0xD9, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
        0x20, 0x03, 0x24, 0x00, 0x01, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x00,
        0x3B, 0xD9, 0xFF, 0xFF, 0x0C, 0x00, 0x00, 0x00, 0x42, 0x6F, 0x73, 0x73,
        0x45, 0x73, 0x63, 0x61, 0x70, 0x65, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x0B, 0x02, 0x10, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xF9, 0x01, 0x10, 0x00, 0x00, 0x00, 0xFF, 0x00,
        0x00, 0x00, 0x00, 0x00
    };
    static char th16_spbugfix_str1[] { "BossDeadB" };
#ifdef THPRAC_PORTABLE
    THPRAC_NOINLINE int TH16SPEclPatch(const char* sub_str, std::span<uint8_t> script)
    {
#else
    __declspec(noinline) int TH16SPEclPatch(char* sub_str)
    {
#endif
        int signal = 0;
#ifndef THPRAC_PORTABLE
        void* ecl_addr;
#endif
        if (!strcmp(sub_str, "BossCard1Hide")) {
            signal = 1;
            return signal;
        } else if (!strcmp(sub_str, "Boss2")) {
            signal = 2;
#ifndef THPRAC_PORTABLE
            ecl_addr = sub_str - 0x74c0;
#endif
        } else if (!strcmp(sub_str, "Boss2B")) {
            signal = 3;
#ifndef THPRAC_PORTABLE
            ecl_addr = sub_str - 0x7d94;
#endif
        } else if (!strcmp(sub_str, "Boss3")) {
            signal = 2;
#ifndef THPRAC_PORTABLE
            ecl_addr = sub_str - 0x9d24;
#endif
        } else if (!strcmp(sub_str, "Boss3B")) {
            signal = 3;
#ifndef THPRAC_PORTABLE
            ecl_addr = sub_str - 0xa344;
#endif
        } else if (!strcmp(sub_str, "Boss4B")) {
            signal = 3;
            return signal;
        } else if (!strcmp(sub_str, "BossDeadB")) {
            signal = 3;
            return signal;
        } else {
            return signal;
        }

        VFile ecl;
#ifdef THPRAC_PORTABLE
        if (script.size() < 0x10f4c) return 0;
        ecl.SetFile(script.data(), script.size());
#else
        ecl.SetFile(ecl_addr, 0x10f4c);

#endif
        ecl.SetPos(0x1068c);
        ecl << 0 << 0x0018000C << 0x02ff0000 << 0x00000000 << 0x40c - 0x1068c << 0;

        ecl.SetPos(0x40c);
        ecl.Write(th16_spbugfix_ecl1, 448);
        ecl << 0 << 0x0018000C << 0x02ff0000 << 0x00000000 << 0x106bc - (0x40c + 448) << 0;

        return signal;
    }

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

#ifndef THPRAC_PORTABLE
    HOOKSET_DEFINE(THMainHook)
    EHOOK_DY(th16_inf_lives, 0x00443D39,1,{
        if ((*(THOverlay::singleton().mInfLives))) {
            if (!g_adv_igi_options.map_inf_life_to_no_continue) {
                pCtx->Eax++;
            } else {
                if (*(DWORD*)(0x4A57F4) == 0)
                    pCtx->Eax++;
            }
        }
    })
    EHOOK_DY(th16_spbugfix, 0x4214fa, 6, {
        char* sub_str;
        int signal;
        sub_str = (char*)pCtx->Esi;
        sub_str += 0x20;

        signal = 0;
        if (thPracParam.bug_fix && (*((int32_t*)0x4a5bec) & 0x30) == 32 && *((int32_t*)0x4a5790) == 5) {
            signal = TH16SPEclPatch(sub_str);
            if (signal == 1) {
                *(DWORD*)(pCtx->Ebp - 0x420) = pCtx->Eax;
                pCtx->Eip = 0x422a9b;
            } else if (signal == 2) {
                *(*((int32_t**)0x4a6dc0) + 6) = 0;
            } else if (signal == 3) {
                *(*((int32_t**)0x4a6dc0) + 6) = 0;

                pCtx->Esi = asm_call<0x4251d0, Thiscall, DWORD>(pCtx->Edi, 2);
                pCtx->Eax = asm_call<0x4251d0, Thiscall, DWORD>(pCtx->Edi, 0);

                PushHelper32(pCtx, (DWORD)th16_spbugfix_str1);
                pCtx->Eip = 0x42159b;
            }
        }
    })
    EHOOK_DY(th16_everlasting_bgm, 0x45ed00, 1, {
        int32_t retn_addr = ((int32_t*)pCtx->Esp)[0];
        int32_t bgm_cmd = ((int32_t*)pCtx->Esp)[1];
        int32_t bgm_id = ((int32_t*)pCtx->Esp)[2];
        // 4th stack item = i32 call_addr

        bool el_switch;
        bool is_practice;
        bool result;

        el_switch = *(THOverlay::singleton().mElBgm) && !THGuiRep::singleton().mRepStatus && (thPracParam.mode == 1) && thPracParam.section;
        is_practice = (*((int32_t*)0x4a5bec) & 0x1);
        result = ElBgmTest<0x43c423, 0x42d6b9, 0x43f199, 0x4409c0, 0xffffffff>(
            el_switch, is_practice, retn_addr, bgm_cmd, bgm_id, 0xffffffff);

        if (result) {
            pCtx->Eip = 0x45ed93;
        }
    })
    EHOOK_DY(th16_param_reset, 0x44b610, 7, {
        thPracParam.Reset();
        thSubSeasonB = -1;
    })
    EHOOK_DY(th16_prac_menu_1, 0x450f60, 5, {
        THGuiPrac::singleton().State(1);
    })
    EHOOK_DY(th16_prac_menu_2, 0x450f83, 3, {
        THGuiPrac::singleton().State(2);
    })
    EHOOK_DY(th16_prac_menu_3, 0x4512cc, 7, {
        THGuiPrac::singleton().State(3);
    })
    EHOOK_DY(th16_prac_menu_4, 0x45136d, 7, {
        THGuiPrac::singleton().State(4);
    })
    PATCH_DY(th16_prac_menu_enter_1, 0x451044, "eb")
    EHOOK_DY(th16_prac_menu_enter_2, 0x451327, 5, {
        // Change sub-season to dog days if playing extra
        if (thPracParam.stage == 6) {
            thSubSeasonB = *((int32_t*)0x4a57ac);
            *((int32_t*)0x4a57ac) = 4;
        }

        pCtx->Ecx = thPracParam.stage;
    })
    PATCH_DY(th16_disable_prac_menu_1, 0x4514d1, "eb3b")
    EHOOK_DY(th16_menu_rank_fix, 0x44097f, 5, {
        *((int32_t*)0x4a57c8) = -1; // Reset spell practice ID
        *((int32_t*)0x4a57b4) = *((int32_t*)0x49f274); // Restore In-game rank to menu rank
        if (thSubSeasonB != -1) // Restore sub-season
        {
            *((int32_t*)0x4a57ac) = thSubSeasonB;
            thSubSeasonB = -1;
        }
    })
    EHOOK_DY(th16_patch_main, 0x42d1ec, 1, {
        if (thPracParam.mode == 1) {
            *(int32_t*)(0x4a57b0) = (int32_t)(thPracParam.score / 10);
            *(int32_t*)(0x4a57f4) = thPracParam.life;
            *(int32_t*)(0x4a5800) = thPracParam.bomb;
            *(int32_t*)(0x4a5804) = thPracParam.bomb_fragment;
            *(int32_t*)(0x4a57e4) = thPracParam.power;
            *(int32_t*)(0x4a57d8) = thPracParam.value * 100;
            *(int32_t*)(0x4a57c0) = thPracParam.graze;
            int seasons[] = { 0, 100, 230, 390, 590, 840, 1140,0 };
            switch (thPracParam.season_gauge) {
            case 0:
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
                *(int32_t*)(0x4a5808) = std::clamp(static_cast<int>(seasons[thPracParam.season_gauge] + floorf(thPracParam.season_gauge_percent * (seasons[thPracParam.season_gauge + 1] - seasons[thPracParam.season_gauge]))),
                    seasons[thPracParam.season_gauge],
                    seasons[thPracParam.season_gauge + 1] - 1);
                break;
            case 6:
                *(int32_t*)(0x4a5808) = 1140;
                break;
            default:
                *(int32_t*)(0x4a5808) = 0;
                break;
            }

            if (*(int32_t*)(0x4a57b4) == 4) {

                if (thPracParam.score >= 100000000)
                    *(int32_t*)(0x4a57fc) = 6;
                else if (thPracParam.score >= 80000000)
                    *(int32_t*)(0x4a57fc) = 5;
                else if (thPracParam.score >= 60000000)
                    *(int32_t*)(0x4a57fc) = 4;
                else if (thPracParam.score >= 40000000)
                    *(int32_t*)(0x4a57fc) = 3;
                else if (thPracParam.score >= 20000000)
                    *(int32_t*)(0x4a57fc) = 2;
                else if (thPracParam.score >= 10000000)
                    *(int32_t*)(0x4a57fc) = 1;
            } else {
                if (thPracParam.score >= 10000000000)
                    *(int32_t*)(0x4a57fc) = 11;
                else if (thPracParam.score >= 1000000000)
                    *(int32_t*)(0x4a57fc) = 10;
                else if (thPracParam.score >= 500000000)
                    *(int32_t*)(0x4a57fc) = 9;
                else if (thPracParam.score >= 250000000)
                    *(int32_t*)(0x4a57fc) = 8;
                else if (thPracParam.score >= 150000000)
                    *(int32_t*)(0x4a57fc) = 7;
                else if (thPracParam.score >= 100000000)
                    *(int32_t*)(0x4a57fc) = 6;
                else if (thPracParam.score >= 70000000)
                    *(int32_t*)(0x4a57fc) = 5;
                else if (thPracParam.score >= 40000000)
                    *(int32_t*)(0x4a57fc) = 4;
                else if (thPracParam.score >= 20000000)
                    *(int32_t*)(0x4a57fc) = 3;
                else if (thPracParam.score >= 10000000)
                    *(int32_t*)(0x4a57fc) = 2;
                else if (thPracParam.score >= 5000000)
                    *(int32_t*)(0x4a57fc) = 1;
            }

            THSectionPatch();
        } else if (thPracParam.mode == 2) {
            switch (thPracParam.season_gauge) {
            case 1:
                *(int32_t*)(0x4a5808) = 100;
                break;
            case 2:
                *(int32_t*)(0x4a5808) = 230;
                break;
            case 3:
                break;
            case 4:
                *(int32_t*)(0x4a5808) = 580;
                break;
            case 5:
                *(int32_t*)(0x4a5808) = 840;
                break;
            case 6:
                *(int32_t*)(0x4a5808) = 1140;
                break;
            default:
                *(int32_t*)(0x4a5808) = 0;
                break;
            }

            ECLHelper ecl;
            ecl.SetBaseAddr((void*)GetMemAddr(0x4a6dc0, 0x17c, 0xC));
            THPatchSP(ecl);
        }
        thPracParam._playLock = true;
    })
    EHOOK_DY(th16_bgm, 0x42de8c, 2, {
        if (THBGMTest()) {
            PushHelper32(pCtx, 1);
            pCtx->Eip = 0x42de8e;
        }
    })
    EHOOK_DY(th16_rep_save, 0x448be4, 5, {
        char* repName = (char*)(pCtx->Esp + 0x38);
        if (thPracParam.mode == 1) {
            THSaveReplay(repName);
        } else if (thPracParam.mode == 2) {
            if (thPracParam.season_gauge != 3 || thPracParam.phase || thPracParam.bug_fix)
                THSaveReplay(repName);
        }
    })
    EHOOK_DY(th16_rep_menu_1, 0x4518a6, 3, {
        THGuiRep::singleton().State(1);
    })
    EHOOK_DY(th16_rep_menu_2, 0x4519c6, 5, {
        THGuiRep::singleton().State(2);
    })
    EHOOK_DY(th16_rep_menu_3, 0x451b86, 2, {
        THGuiRep::singleton().State(3);
    })
    PATCH_DY(th16_spmenu_alt_1, 0x455da6, "83c4109090")
    PATCH_DY(th16_spmenu_alt_2, 0x455e75, "9090909090")
    PATCH_DY(th16_spmenu_alt_3, 0x456b8b, "90e9")
    PATCH_DY(th16_spmenu_alt_4, 0x456bb8, "90e9")
    EHOOK_DY(th16_sp_menu_1, 0x455dbc, 7, {
        THGuiSP::singleton().State(1);
    })
    EHOOK_DY(th16_sp_menu_2, 0x455dff, 3, {
        THGuiSP::singleton().State(2);
    })
    EHOOK_DY(th16_sp_menu_3, 0x455eeb, 7, {
        THGuiSP::singleton().State(3);
    })
    EHOOK_DY(th16_sp_menu_4, 0x455fee, 7, {
        THGuiSP::singleton().State(4);
    })
    EHOOK_DY(th16_sp_menu_5, 0x455fe3, 5, {
        THGuiSP::singleton().State(5);
    })

    EHOOK_DY(th16_update, 0x40156f, 1, {
        GameGuiBegin(IMPL_WIN32_DX9, !THAdvOptWnd::singleton().IsOpen());

        // Gui components update
        THGuiPrac::singleton().Update();
        THGuiRep::singleton().Update();
        THOverlay::singleton().Update();
        THGuiSP::singleton().Update();
        TH16InGameInfo::singleton().Update();

        auto p = ImGui::GetOverlayDrawList();
        // in case boss movedown do not disabled when playing normal games
        {
            if (THAdvOptWnd::singleton().forceBossMoveDown) {
                auto sz = ImGui::CalcTextSize(S(TH_BOSS_FORCE_MOVE_DOWN));
                p->AddRectFilled({ 240.0f, 0.0f }, { sz.x + 240.0f, sz.y }, 0xFFCCCCCC);
                p->AddText({ 240.0f, 0.0f }, 0xFFFF0000, S(TH_BOSS_FORCE_MOVE_DOWN));
            }
        }

        if (g_adv_igi_options.show_keyboard_monitor && GetMemContent(PLAYER_PTR))
            KeysHUD(16, { 1280.0f, 0.0f }, { 840.0f, 0.0f }, g_adv_igi_options.keyboard_style);

        RenderLockTimer(p);
        GameUpdateOuter(p, 16);

        bool drawCursor = THAdvOptWnd::StaticUpdate() || THGuiPrac::singleton().IsOpen() || THGuiSP::singleton().IsOpen();
        GameGuiEnd(drawCursor);
    })
    EHOOK_DY(th16_player_state, 0x442560, 1,
        {
            if (g_adv_igi_options.show_keyboard_monitor)
                RecordKey(16, *(DWORD*)(0x4A52C8));
        })
    EHOOK_DY(th16_render, 0x40168a, 1, {
        GameGuiRender(IMPL_WIN32_DX9);
    })
    HOOKSET_ENDDEF()

    HOOKSET_DEFINE(THInGameInfo)
    EHOOK_DY(th16_game_start, 0x42E5AE,7, // gamestart-bomb set
    {
        TH16InGameInfo::singleton().mBombCount = 0;
        TH16InGameInfo::singleton().mMissCount = 0;
        TH16InGameInfo::singleton().mReleaseCount = 0;
    })
    EHOOK_DY(th16_bomb_dec, 0x40DB9C,5, // bomb dec
    {
        TH16InGameInfo::singleton().mBombCount++;
    })
    EHOOK_DY(th16_life_dec, 0x443D3A,5, // life dec
    {
        TH16InGameInfo::singleton().mMissCount++;
        FastRetry(thPracParam.mode);
    })
    EHOOK_DY(th16_release, 0x40DC8A,10,
    {
        TH16InGameInfo::singleton().mReleaseCount++;
    })
    EHOOK_DY(th16_lock_timer1, 0x426D4B,10, // initialize
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th16_lock_timer2, 0x424E40,1, // SetNextPattern case 514
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th16_lock_timer3, 0x420665,2, // set boss mode case 512
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th16_lock_timer4, 0x42509A,6, // decrease time (update)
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
        GameGuiInit(IMPL_WIN32_DX9, 0x4c10d8, 0x4d7ce0,
            Gui::INGAGME_INPUT_GEN2, 0x4a50bc, 0x4a50b8, 0,
            (*((int32_t*)0x4d9d1c) >> 2) & 0xf);
        SetDpadHook(0x401B0A, 3);
        // Gui components creation
        THGuiPrac::singleton();
        THGuiRep::singleton();
        THOverlay::singleton();
        THGuiSP::singleton();
        TH16InGameInfo::singleton();

        // Hooks
        EnableAllHooks(THMainHook);
        EnableAllHooks(THInGameInfo);
        // Gui::ImplDX9NewFrame();
        //  Reset thPracParam

        // Replay user menu (null) fix
        DWORD oldProtect;
        VirtualProtect((void*)0x493708, 4, PAGE_EXECUTE_READWRITE, &oldProtect);
        *(const char**)(0x493708) = "%s  %s %.2d/%.2d/%.2d %.2d:%.2d %s %s %s %s %2.1f%%";
        VirtualProtect((void*)0x493708, 4, oldProtect, &oldProtect); 

        thPracParam.Reset();
    }

    HOOKSET_DEFINE(THInitHook)
    PATCH_DY(th16_disable_demo, 0x44afb0, "ffffff7f")
    PATCH_DY(th16_disable_mutex, 0x4598db, "90e9")
    PATCH_DY(th16_startup_1, 0x44ac1f, "9090")
    PATCH_DY(th16_startup_2, 0x44b672, "eb")
    EHOOK_DY(th16_gui_init_1, 0x44bdc1, 3, {
        self->Disable();
        THGuiCreate();
    })
    EHOOK_DY(th16_gui_init_2, 0x45b788, 1, {
        self->Disable();
        THGuiCreate();
    })
    HOOKSET_ENDDEF()
}

void TH16Init()
{
    EnableAllHooks(TH16::THInitHook);
    InitHook(16,(void*)0x45b8da, (void*)0x45b6ad);
}
#else
    MOD_HOOK(th16::sdl::Application::initialize, REQUIRE_BEFORE_CALL, &th16::GameSession::attach_device)
    bool THGuiCreate(th16::sdl::Application& self, std::string& failure)
    {
        game_state = &self;
        if (g_gameGuiContext) return true;
        InitHook(16);
        auto* saved = ImGui::GetCurrentContext();
        if (!GameGuiInit(Gui::INGAGME_INPUT_GEN2, reinterpret_cast<intptr_t>(&pressedKeys),
                         reinterpret_cast<intptr_t>(&repeatedKeys))) {
            ReleaseCursor();
            ImGui::DestroyContext(g_gameGuiContext);
            g_gameGuiContext = nullptr;
            ImGui::SetCurrentContext(saved);
            failure = "Cannot initialize practice fonts or renderer";
            return false;
        }
        if (Sdl::locale >= 0) Gui::LocaleSet(static_cast<Gui::locale_t>(Sdl::locale));
        Gui::MenuChordInitArrays();
        THGuiPrac::singleton();
        THGuiRep::singleton();
        THGuiSP::singleton();
        THOverlay::singleton();
        TH16InGameInfo::singleton();
        THAdvOptWnd::singleton();
        if (saved) ImGui::SetCurrentContext(saved);
        return true;
    }

    MOD_HOOK(th16::GameSession::logic_step, AFTER_CALL, &th16::GameSession::sample_input)
    void th16_player_state(th16::GameSession& self)
    {
        const auto& input = self.supervisor.input;
        pressedKeys = input.pressed;
        repeatedKeys = input.repeat;
        if (g_adv_igi_options.show_keyboard_monitor) RecordKey(16, input.held);
    }
    MOD_HOOK(touhou::sdl::Renderer::commit, BEFORE_CALL, &SDL_GL_SwapWindow)
    void THGuiUpdate()
    {
        if (!g_gameGuiContext) return;
        auto* saved = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(g_gameGuiContext);
        GameGuiBegin(IMPL_SDL_GL, !THAdvOptWnd::singleton().IsOpen());
        THGuiPrac::singleton().Update();
        THGuiSP::singleton().Update();
        THOverlay::singleton().Update();
        TH16InGameInfo::singleton().Update();
        THAdvOptWnd::singleton().FpsUpd();

        auto p = ImGui::GetOverlayDrawList();
        {
            if (THAdvOptWnd::singleton().forceBossMoveDown) {
                auto sz = ImGui::CalcTextSize(S(TH_BOSS_FORCE_MOVE_DOWN));
                p->AddRectFilled({ 120.0f, 0.0f }, { sz.x + 120.0f, sz.y }, 0xFFCCCCCC);
                p->AddText({ 120.0f, 0.0f }, 0xFFFF0000, S(TH_BOSS_FORCE_MOVE_DOWN));
            }
        }

        if (g_adv_igi_options.show_keyboard_monitor && Playing()) {
            g_adv_igi_options.keyboard_style.size = { 36.0f, 36.0f };
            KeysHUD(16, { 1280.0f, 0.0f }, { 840.0f, 0.0f }, g_adv_igi_options.keyboard_style);
        }

        RenderLockTimer(p);
        GameUpdateOuter(p, 16);

        GameGuiEnd(THAdvOptWnd::StaticUpdate() || THGuiPrac::singleton().IsOpen() || THGuiSP::singleton().IsOpen());
        GameGuiRender(IMPL_SDL_GL);
        ImGui::SetCurrentContext(saved);
    }

    static std::vector<const th16::EclResource*> modifiedScripts;
    static bool selectingSpell;
    static void restoreSubSeason(th16::GameGlobals& globals)
    {
        if (thSubSeasonB >= 0) {
            globals.season = thSubSeasonB;
            globals.difficulty = globals.last_difficulty;
            thSubSeasonB = -1;
        }
    }
    MOD_HOOK(th16::GameSession::activate_title_menu, HEAD)
    void th16_param_reset(th16::GameGlobals& globals)
    {
        restoreSubSeason(globals);
        selectingSpell = false;
        modifiedScripts.clear();
        THGuiRep::singleton().State(1);
        THGuiPrac::singleton().Close();
        THGuiSP::singleton().Close();
    }

    MOD_HOOK(th16::TitleScene::tick_idle_demo, MODIFY_CONSTANT, 1800, 1)
    int th16_disable_demo(int limit) { return 0x7fffffff; }

    MOD_HOOK(th16::TitleScene::update_stage, CASE, 0)
    void th16_prac_menu_1(th16::GameGlobals& g)
    {
        THGuiPrac::singleton().State(1, g.difficulty);
    }
    MOD_HOOK(th16::TitleScene::update_stage, MODIFY_VARIABLE, "edge", 1)
    unsigned th16_prac_menu_2(unsigned edge)
    {
        THGuiPrac::singleton().State(2, game_state->session.globals.difficulty);
        return edge & ~(th16::InputState::kUp | th16::InputState::kDown);
    }
    MOD_HOOK(th16::TitleScene::update_stage, MODIFY_VARIABLE, "unlocked", 1)
    bool th16_prac_menu_3(bool unlocked)
    {
        THGuiPrac::singleton().State(3, game_state->session.globals.difficulty);
        return true;
    }
    MOD_HOOK(th16::TitleScene::update_stage, AFTER_CALL, &th16::TitleScene::set_sub, 2, 4)
    void th16_prac_menu_4(th16::GameGlobals& g)
    {
        THGuiPrac::singleton().State(4, g.difficulty);
    }
    MOD_HOOK(th16::TitleScene::update_stage, AFTER_CALL, &th16::TitleScene::set_sub, 3, 4)
    void th16_prac_start(th16::TitleScene& self, th16::GameGlobals& g)
    {
        self.cursor.count = 7;
        self.cursor.set(thPracParam.stage);
        if (thPracParam.stage == 6) {
            thSubSeasonB = g.season;
            g.season = 4;
            g.difficulty = 4;
        }
    }
    MOD_HOOK(th16::TitleScene::draw_stage_practice_scores, CANCEL_IF)
    bool th16_disable_prac_menu() { return !THGuiPrac::singleton().IsClosed(); }

    MOD_HOOK(th16::TitleScene::update_spell_shot, CANCEL_IF)
    bool th16_sp_menu(th16::TitleScene& self, const th16::InputState& input)
    {
        if (self.sub != 2 || self.cursor.index < 0 || self.cursor.index >= 5) return false;
        const auto id = self.spell_slot_ids[self.cursor.index];
        if (id < 0) return false;
        const bool confirm = input.pressed & th16::InputState::kConfirmMask;
        const bool cancel = input.pressed & th16::InputState::kCancelMask;
        auto& sp = THGuiSP::singleton();
        if (!selectingSpell) {
            if (!confirm || cancel) return false;
            sp.State(1, id);
            selectingSpell = true;
            return true;
        }
        sp.State(2, id);
        if (cancel) {
            sp.State(4, id);
            selectingSpell = false;
            self.sfx(9);
        } else if (confirm && sp.IsOpen()) {
            sp.State(3, id);
            int season = 0;
            sp.State(5, id, &season);
            selectingSpell = false;
            self.sfx(7);
            self.bgm_fade();
            self.transition_effect();
            self.launch_spell_practice(self.cursor.index, season);
        }
        return true;
    }

    MOD_HOOK(th16::ReplayFile::open, HEAD)
    void th16_rep_menu_2(const th16::u8* bytes, th16::u32 size)
    {
        THGuiRep::singleton().State(2, { bytes, bytes ? size : 0u });
    }

    MOD_HOOK(th16::GameSession::bind_loaded_replay_, HEAD)
    void th16_rep_menu_3()
    {
        thPracParam.Reset();
        THGuiRep::singleton().State(3);
    }

    MOD_HOOK(th16::ReplayRecording::encode, REQUIRE_BEFORE_CALL, &th16::ReplayFile::encode)
    bool th16_rep_save(std::vector<th16::u8>& user_blocks, std::string& error)
    {
        if (!thPracParam.mode || THSaveReplay(user_blocks, 64u * 1024 * 1024)) return true;
        error = "Cannot append TH16 practice settings to replay";
        return false;
    }

    MOD_HOOK(th16::GameSession::enter_game, BEFORE_CALL, &th16::GameSession::create_stage)
    void th16_patch_main(th16::GameGlobals& globals)
    {
        auto& info = TH16InGameInfo::singleton();
        info.mMissCount = info.mBombCount = info.mReleaseCount = 0;
        g_lock_timer = 0;
        g_lock_timer_flag = false;
        if (!thPracParam.mode) return;
        if (globals.mode() != thPracParam.mode ||
            (thPracParam.mode == 1 && globals.stage != thPracParam.stage + 1)) {
            thPracParam.Reset();
            return;
        }
        constexpr int seasons[] = { 0, 100, 230, 390, 590, 840, 1140 };
        const int level = std::clamp(thPracParam.season_gauge, 0, 6);
        if (thPracParam.mode == 2) {
            if (level != 3) globals.season_gauge = level == 4 ? 580 : seasons[level];
            return;
        }
        globals.score = int(thPracParam.score / 10);
        globals.lives = thPracParam.life;
        globals.bombs = thPracParam.bomb;
        globals.bomb_fragments = thPracParam.bomb_fragment;
        globals.power = std::min(thPracParam.power, globals.power_max);
        globals.point_value = thPracParam.value * 100;
        globals.graze = thPracParam.graze;
        globals.season_gauge = seasons[level];
        if (level < 6) {
            const auto span = seasons[level + 1] - seasons[level];
            globals.season_gauge += std::clamp(int(std::floor(thPracParam.season_gauge_percent * span)), 0, span - 1);
        }
        globals.extend_index = 0;
        while (globals.extend_index < (globals.difficulty == 4 ? 6 : 11) &&
               uint32_t(globals.score) >= globals.extend_threshold()) ++globals.extend_index;
    }

    MOD_HOOK(th16::GameSession::enter_game, REQUIRE_BEFORE_CALL, &th16::GameSession::bind_spellcard)
    bool th16_patch_stage(th16::GameSession& self, std::string& failure)
    {
        modifiedScripts.clear();
        if (!thPracParam.mode || !(thPracParam.section || thPracParam.phase || thPracParam.bug_fix)) return true;
        auto& program = self.game.enemies.program;
        std::vector<std::span<uint8_t>> files;
        for (auto& resource : program.files) files.emplace_back(resource->bytes);
        ECLHelper ecl;
        ecl.SetBaseAddr(files);
        if (thPracParam.mode == 1) THSectionPatch(ecl);
        else THPatchSP(ecl, self.globals.replay_slot);
        if (!ecl.valid) {
            failure = "TH16 practice section outside ECL";
            return false;
        }
        for (auto& resource : program.files) modifiedScripts.push_back(resource.get());
        return true;
    }

    MOD_HOOK(th16::EclContext::select_routine, BEFORE_STORE, &th16::EclContext::routine)
    void th16_patch_bounds(th16::EclContext& self, th16::i32 id)
    {
        const auto* file = self.program->definitions[id].file;
        if (std::find(modifiedScripts.begin(), modifiedScripts.end(), file) == modifiedScripts.end()) return;
        self.routine_start = int(self.program->subroutine(id).offset + 16);
        self.code = file->bytes.data();
        self.code_size = uint32_t(file->bytes.size());
    }

    MOD_HOOK(th16::Enemy::execute, AFTER_CALL, &th16::Enemy::set_interrupt, 0, 2)
    void th16_sp_bug_fix(th16::Enemy& self, th16::EclContext& ctx, th16::i32 slot,
                         th16::i32 life_threshold, th16::i32 time_threshold)
    {
        if (!thPracParam.bug_fix || !self.globals || self.globals->stage != 5 ||
            !ctx.instruction || ctx.instruction->length <= 32) return;
        const auto* name = reinterpret_cast<const char*>(ctx.instruction) + 32;
        if (!std::memchr(name, 0, ctx.instruction->length - 32)) return;
        const auto* source = ctx.program->definitions[ctx.routine].file;
        for (const auto& resource : ctx.program->files) {
            if (source != resource.get()) continue;
            const int signal = TH16SPEclPatch(name, resource->bytes);
            if (signal == 1) self.set_interrupt(slot, life_threshold, time_threshold, name);
            if (signal == 3) self.set_interrupt(slot, 0, time_threshold, th16_spbugfix_str1);
            break;
        }
    }

    MOD_HOOK(th16::Player::hit, CANCEL_IF)
    bool th16_muteki() { return *THOverlay::singleton().mMuteki; }

    MOD_HOOK(th16::Player::die, GUARD_STORE, &th16::GameGlobals::lives)
    bool th16_inf_lives(th16::GameGlobals& globals)
    {
        ++TH16InGameInfo::singleton().mMissCount;
        return !*THOverlay::singleton().mInfLives ||
            (g_adv_igi_options.map_inf_life_to_no_continue && globals.lives != 0);
    }

    MOD_HOOK(th16::Player::scatter_death_items, GUARD_STORE, &th16::GameGlobals::power)
    bool th16_inf_power() { return !*THOverlay::singleton().mInfPower; }

    MOD_HOOK(th16::Player::update, CASE, 4)
    void th16_auto_bomb(th16::Player& self)
    {
        if (*THOverlay::singleton().mAutoBomb && self.state_timer.current <= 7 &&
            self.bomb && self.bomb->usable()) {
            self.bomb->start();
            self.recover_from_deathbomb();
        }
    }

    MOD_HOOK(th16::Bomb::usable, GUARD_FIELD, &th16::GameGlobals::bombs)
    bool th16_bomb_check() { return !*THOverlay::singleton().mInfBombs; }

    static int savedGauge;
    MOD_HOOK(th16::Bomb::start, AFTER_STORE, &th16::Bomb::active)
    void th16_bomb_start(th16::Bomb& self)
    {
        auto& g = *self.ctx.globals;
        if (self.role == th16::Bomb::Role::Main) {
            ++TH16InGameInfo::singleton().mBombCount;
            if (*THOverlay::singleton().mInfBombs) ++g.bombs;
        } else {
            ++TH16InGameInfo::singleton().mReleaseCount;
            savedGauge = g.season_gauge;
        }
    }

    MOD_HOOK(th16::Bomb::start, FALLTHROUGH)
    void th16_inf_season(th16::GameGlobals& globals)
    {
        if (*THOverlay::singleton().mInfSubPower) globals.season_gauge = savedGauge;
    }

    MOD_HOOK(th16::Enemy::resolve_hits, CANCEL_WITH)
    std::optional<int> th16_enemy_muteki()
    {
        if (*THOverlay::singleton().mEnemyMuteki) return 0;
        return {};
    }

    MOD_HOOK(th16::Enemy::update, GUARD_RECEIVER, &th16::Timer::tick, &th16::Enemy::life_timer)
    bool th16_time_lock(th16::Enemy& self)
    {
        if (!(self.flags & 0x800000u) || !*THOverlay::singleton().mTimeLock) return true;
        g_lock_timer_flag = true;
        return false;
    }
    MOD_HOOK(th16::EclContext::step, HEAD)
    void th16_main_lock(th16::EclContext& self, float& elapsed)
    {
        if (!Playing() || !*THOverlay::singleton().mTimeLock || !self.program || self.routine < 0) return;
        auto& s = game_state->session;
        if ((s.globals.stage == 4 || s.globals.stage == 5) && s.game.enemies.boss_ids[0] &&
            self.program->subroutine(self.routine).name == "MainLatter") elapsed = 0;
    }

    MOD_HOOK(th16::Spellcard::update, GUARD_RECEIVER, &th16::Timer::tick, &th16::Spellcard::timer)
    bool th16_spell_timer() { return !*THOverlay::singleton().mTimeLock; }

    MOD_HOOK(th16::Spellcard::update, GUARD_STORE, &th16::Spellcard::bonus)
    bool th16_spell_bonus() { return !*THOverlay::singleton().mTimeLock; }

    MOD_HOOK(th16::Spellcard::draw_text, MODIFY_CONSTANT, 100, 2)
    int th16_master_disable(int limit)
    {
        return g_adv_igi_options.disable_master_autoly ? INT_MAX : limit;
    }

    MOD_HOOK(th16::Enemy::execute, AFTER_STORE, &th16::Enemy::bound_size)
    void th16_bossmovedown(th16::Enemy& self)
    {
        if (!THAdvOptWnd::singleton().forceBossMoveDown) return;
        const float delta = self.bound_size.y * g_bossMoveDownRange;
        self.bound_center.y += delta * 0.5f;
        self.bound_size.y -= delta;
    }

    MOD_HOOK(th16::Gui::stage_clear, BEFORE_FIELD, &th16::Gui::on_practice_result)
    void th16_all_clear_bonus(th16::Gui& self)
    {
        auto& g = *self.globals;
        if (!THAdvOptWnd::singleton().AllClearBonus() || g.mode() != 1 || g.stage != 6) return;
        const int bonus = (g.bombs + g.lives * 5) * 1000000;
        g.add_score(bonus, [&self]() { self.celebrate_extend(); });
        self.clear_bonus += bonus;
    }

    MOD_HOOK(th16::AnmManager::release, BEFORE_STORE, &th16::AnmVm::root)
    void th16_crash_fix(th16::AnmManager& self, th16::AnmVm& vm)
    {
        if (!g_adv_igi_options.th16_fix_crash) return;
        for (auto& head : self.layer_heads_) {
            for (auto** link = &head; *link; link = &(*link)->layer_next) {
                if (*link != &vm) continue;
                *link = vm.layer_next;
                break;
            }
        }
        vm.layer_next = nullptr;
    }

    MOD_HOOK(th16::GameGlobals::credit_score, CANCEL_IF)
    bool th16_score_add(th16::GameGlobals& self, th16::i32 value)
    {
        if (!g_adv_igi_options.th16_uncap_score) return false;
        const uint64_t sum = uint64_t(uint32_t(self.score)) + uint32_t(value / 10);
        self.score = int32_t(std::min<uint64_t>(sum, UINT32_MAX));
        return true;
    }

    MOD_HOOK(th16::GameGlobals::reached_extend, CANCEL_WITH)
    std::optional<bool> th16_extend(const th16::GameGlobals& self)
    {
        if (!g_adv_igi_options.th16_uncap_score) return {};
        return self.extend_index < 238 && uint32_t(self.score) >= self.extend_threshold();
    }

    MOD_HOOK(th16::GameGlobals::limit_score, CANCEL_IF)
    bool th16_score_uncap() { return g_adv_igi_options.th16_uncap_score; }

    static bool ElBgm()
    {
        return *THOverlay::singleton().mElBgm && !THGuiRep::singleton().mRepStatus &&
            thPracParam.mode == 1 && thPracParam.section;
    }
    MOD_HOOK(th16::GameSession::unload_bgm, CANCEL_IF)
    bool th16_everlasting_bgm(th16::GameSession& self)
    {
        return ElBgm() && (self.supervisor.current == th16::SceneId::Restart ||
            self.supervisor.current == th16::SceneId::RestartPractice);
    }
    MOD_HOOK(th16::GameSession::prepare_stage_bgm, CANCEL_IF)
    bool th16_bgm_preload(th16::GameSession& self)
    {
        return ElBgm() && !self.music.current.empty() && self.music.fade_mode == 0;
    }

    MOD_HOOK(th16::GameManager::start_stage_bgm, CANCEL_IF)
    bool th16_bgm(th16::GameManager& self)
    {
        if (self.music && ElBgm() && !self.music->current.empty() && self.music->fade_mode == 0)
            return true;
        if (!THBGMTest()) return false;
        if (self.music) self.music->play_slot(1);
        if (self.scores && self.entry) self.scores->mark_bgm_heard(self.entry->bgm_boss_track);
        return true;
    }
}
#endif
}
