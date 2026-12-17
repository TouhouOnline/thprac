#include "thprac_games.h"
#ifdef THPRAC_PORTABLE
#include "thprac_version.h"
#include <cstdio>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>
#include <eagler/thprac/PracticeMobilePanels.hpp>
#include "game/GameState.hpp"
#include "game/GameSession.hpp"
#include "game/EclInterpreter.hpp"
#include "game/EnemyLife.hpp"
#include "game/LaserWorld.hpp"
#include "game/StageFlow.hpp"
#include "hooks.hpp"
#include "portable/sdl.hpp"
#include "thprac_games_hooks.h"
#include <bit>
#include <limits>
#include <optional>
#include <algorithm>
#include <array>
#include <unordered_set>
#endif
#include "thprac_utils.h"
#include <format>


namespace THPrac {
namespace TH12 {
    int g_lock_timer = 0;
    bool g_lock_timer_flag = false;

    float g_st6sp1_args[4];
    bool g_st6sp1_testargs = false;

    bool g_show_bullet_hitbox = false;
    struct laser_hitbox_draw {
        ImVec2 posA;
        ImVec2 posB;
        ImVec2 posC;
        ImVec2 posD;
    };
    std::vector<laser_hitbox_draw> g_th12_laser_hit_draw_vec;

    constexpr uint32_t playerDmgSrcCnt = 0x80;

    struct PlayerDamageSource {
        char gap0[0x70];
        uint32_t flags; // 0x70
    };

#ifdef THPRAC_PORTABLE
    static bool gameVisible;
    static uint32_t pressedKeys, repeatedKeys;
#else
    struct Player {
        char gap0[35208];
        PlayerDamageSource damage_sources[129];
        char gapC3FC[4];
        Timer iframes;
        char gapC414[388];
        int32_t field_C598;
    };

    static_assert(offsetof(Player, iframes) == 0xc400);

#define player (*(Player**)0x4b4514)
    enum addrs {
        CHARA = 0x4b0c90,
        SUBSHOT = 0x4b0c94,
        MODEFLAGS = 0x4b0ce0,
        STAGE_NUM = 0x4b0cb0,
        REPLAY_MGR_PTR = 0x4b4518,
    };

#endif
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
        int32_t power;
        int32_t value;
        int32_t graze;
        int32_t ufo_side;
        int32_t ventra_1;
        int32_t ventra_2;
        int32_t ventra_3;

        int32_t sp_phase;
        float phase1, phase2, phase3, phase4;

        std::vector<PlayerDamageSource> reimuADmgSrcs[5];
#ifdef THPRAC_PORTABLE
        // The host stores DS12 alongside the replay. Never cast a Windows
        // PlayerDamageSource (which contains process addresses) to a host slot.
        std::array<std::vector<int32_t>, 5> reimuAPackets;
#endif
        bool dlg;

        bool _playLock = false;
        void Reset()
        {
            *this = THPracParam{};
        }
        bool ReadJson(std::string& json)
        {
            ParseJson();

            ForceJsonValue(game, "th12");
            GetJsonValue(mode);
            GetJsonValue(stage);
            GetJsonValue(section);
            GetJsonValue(phase);
            GetJsonValueEx(dlg, Bool);

            GetJsonValue(score);
            GetJsonValue(life);
            GetJsonValue(life_fragment);
            GetJsonValue(bomb);
            GetJsonValue(bomb_fragment);
            GetJsonValue(power);
            GetJsonValue(value);
            GetJsonValue(graze);
            GetJsonValue(ufo_side);
            GetJsonValue(ventra_1);
            GetJsonValue(ventra_2);
            GetJsonValue(ventra_3);

            GetJsonValue(sp_phase);
            if (sp_phase)
            {
                GetJsonValue(phase1);
                GetJsonValue(phase2);
                GetJsonValue(phase3);
                GetJsonValue(phase4);
            }

           // deserializing damage source data (for ReimuA bomb desync fix)
            GetJsonVectorArray(reimuADmgSrcs, {
                if (!el.IsArray() || el.Size() != sizeof(PlayerDamageSource) / sizeof(int32_t))
                    return std::nullopt;

                PlayerDamageSource dmgSrc {};
                for (rapidjson::SizeType i = 0; i < el.Size(); i++) {
                    if (!el[i].IsInt()) return std::nullopt;
                    const auto value = el[i].GetInt();
                    std::memcpy(reinterpret_cast<uint8_t*>(&dmgSrc) + sizeof(value) * i,
                                &value, sizeof(value));
                }

                return dmgSrc;
            });


#ifdef THPRAC_PORTABLE
            if (sp_phase < 0 || sp_phase > 3) return false;
            for (const float angle : { phase1, phase2, phase3, phase4 })
                if (!(angle >= -3.1415926f && angle <= 3.1415926f)) return false;
#endif
            return true;
        }
        std::string GetJson()
        {
            if (mode == 0) { // vanilla run mode
                CreateJson();

                AddJsonValueEx(version, GetVersionStr(), jalloc);
                AddJsonValueEx(game, "th12", jalloc);
                AddJsonValue(mode);

                // serializing damage source data (for ReimuA bomb desync fix)
                AddJsonVectorArray(reimuADmgSrcs, {
                    rapidjson::Value dmgSrcArray(rapidjson::kArrayType);

                    for (size_t i = 0; i < sizeof(PlayerDamageSource); i += sizeof(int32_t)) {
                        int32_t value;
                        std::memcpy(&value, reinterpret_cast<const uint8_t*>(&el) + i, sizeof(value));
                        dmgSrcArray.PushBack(value, jalloc);
                    }

                    return dmgSrcArray;
                });

                ReturnJson();
            } else { // thprac mode
                CreateJson();

                AddJsonValueEx(version, GetVersionStr(), jalloc);
                AddJsonValueEx(game, "th12", jalloc);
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
                AddJsonValue(life_fragment);
                AddJsonValue(bomb);
                AddJsonValue(bomb_fragment);
                AddJsonValue(power);
                AddJsonValue(value);
                AddJsonValue(graze);
                AddJsonValue(ufo_side);
                if (ventra_1) {
                    AddJsonValue(ventra_1);
                    if (ventra_2) {
                        AddJsonValue(ventra_2);
                        if (ventra_3) {
                            AddJsonValue(ventra_3);
                        }
                    }
                }

                AddJsonValue(sp_phase);
                if (sp_phase)
                {
                    AddJsonValue(phase1);
                    AddJsonValue(phase2);
                    AddJsonValue(phase3);
                    AddJsonValue(phase4);
                }
                ReturnJson();
            }
        }
    };
    THPracParam thPracParam {};

    class THGuiPrac : public Gui::GameGuiWnd {
        THGuiPrac() noexcept
        {
            *mMode = 1;
            *mLife = 9;
            *mBomb = 9;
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
                mDiffculty = std::clamp(difficulty, 0, 3);
#else
                mDiffculty = *((int32_t*)0x4aebd0);
#endif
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
                thPracParam.mode = *mMode;
                thPracParam.stage = *mStage;
                thPracParam.section = CalcSection();
                thPracParam.phase = SpellPhase() ? *mPhase : 0;
                if (SectionHasDlg(thPracParam.section))
                    thPracParam.dlg = *mDlg;

                thPracParam.score = *mScore;
                thPracParam.life = *mLife;
                thPracParam.life_fragment = *mLifeFragment;
                thPracParam.bomb = *mBomb;
                thPracParam.bomb_fragment = *mBombFragment;
                thPracParam.power = *mPower;
                thPracParam.value = *mValue;
                thPracParam.graze = *mGraze;
                thPracParam.ufo_side = *mUfoSide;

                thPracParam.sp_phase = *mSpPhaseA | (((int)*mSpPhaseB) << 1);
                thPracParam.phase1 = *mSpPhase1;
                thPracParam.phase2 = *mSpPhase2;
                thPracParam.phase3 = *mSpPhase3;
                thPracParam.phase4 = *mSpPhase4;

                if (*mVentra1) {
                    thPracParam.ventra_1 = *mVentra1;
                    if (*mVentra2) {
                        thPracParam.ventra_2 = *mVentra2;
                        if (*mVentra3) {
                            thPracParam.ventra_3 = *mVentra3;
                        }
                    }
                }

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
                SetSize(350.f, 410.f);
                SetPos(260.f, 50.f);
                SetItemWidth(-65.0f);
                break;
            case Gui::LOCALE_EN_US:
                SetSize(425.f, 410.f);
                SetPos(185.f, 50.f);
                SetItemWidth(-65.0f);
                break;
            case Gui::LOCALE_JA_JP:
                SetSize(350.f, 410.f);
                SetPos(260.f, 50.f);
                SetItemWidth(-65.0f);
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
        const th_glossary_t* SpellPhase() { return PhaseNames(CalcSection()); }
        static const th_glossary_t* PhaseNames(int section)
        {
            if (section == TH12_ST6_BOSS8)
                return TH12_SPELL_PHASE4_LOCK;
            else if(section == TH12_ST6_BOSS10) {
                return TH_SPELL_PHASE1;
            } else if (section == TH12_ST7_END_S10) {
                return TH_SPELL_PHASE3;
            } else if (section == 10000 + 4 * 100 + 8) {
                return TH_PHASE_INF_MODE;
            } else if (section == 10000 + 5 * 100 + 6)
            {
                return TH_PHASE_INF_MODE;
            }else if (section == TH12_ST5_MID2) {
                return TH_TIMEOUT_SETTING;
            } else if (section == TH12_ST5_BOSS7) {
                return TH12_ST5_SPELL4_PHASE;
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
                if (*mWarp) {
                    SectionWidget();
                    mPhase(TH_PHASE, SpellPhase());
                }

                auto section = CalcSection();
                if (section == TH12_ST6_BOSS2){
                    mSpPhaseA();
                    ImGui::SameLine();
                    mSpPhaseB();
                    char ch[20];
                    if (*mSpPhaseA) {
                        mSpPhase1("%1.3f");
                        std::snprintf(ch, sizeof(ch), "%1.3f (%1.3f)", *mSpPhase2, *mSpPhase2 / 1.256637f);
                        mSpPhase2(ch);
                        if (ImGui::Button("+1/6##A")){
                            *mSpPhase2 += 0.2094395f;
                            *mSpPhase2 = std::clamp(*mSpPhase2, -3.1415826f, 3.1415926f);
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("-1/6##A")) {
                            *mSpPhase2 -= 0.2094395f;
                            *mSpPhase2 = std::clamp(*mSpPhase2, -3.1415826f, 3.1415926f);
                        }
                    }
                    if (*mSpPhaseB) {
                        mSpPhase3("%1.3f");
                        std::snprintf(ch, sizeof(ch), "%1.3f (%1.3f)", *mSpPhase4, * mSpPhase4 / 1.256637f);
                        mSpPhase4(ch);
                        if (ImGui::Button("+1/6##B")) {
                            *mSpPhase4 += 0.2094395f;
                            *mSpPhase4 = std::clamp(*mSpPhase4, -3.1415826f, 3.1415926f);
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("-1/6##B")) {
                            *mSpPhase4 -= 0.2094395f;
                            *mSpPhase4 = std::clamp(*mSpPhase4, -3.1415826f, 3.1415926f);
                        }
                    }
                    if ((*mSpPhaseA || *mSpPhaseB) && ImGui::Button(S(TH12_PASTE_PHASE))) {
                        auto text = ImGui::GetClipboardText();
                        if (text) {
                            int n = 0;
                            while (isspace(static_cast<unsigned char>(text[n])) && text[n + 1] != 0)
                                n++;
                            // trim
                            float a, b, c, d;
                            if (text && std::sscanf(text + n, "(%f,%f,%f,%f)", &a,&b,&c,&d)==4) {
                                *mSpPhase1 = a;
                                *mSpPhase2 = b;
                                *mSpPhase3 = c;
                                *mSpPhase4 = d;
                            }
                        }
                    }
                }


                mLife();
                mLifeFragment();
                mBomb();
                mBombFragment();
                auto power_str = std::to_string((float)(*mPower) / 100.0f).substr(0, 4);
                mPower(power_str.c_str());
                mUfoSide();
                mVentra1();
                if (*mVentra1) {
                    mVentra2();
                    if (*mVentra2) {
                        mVentra3();
                    }
                }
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
        static bool SectionHasDlg(int32_t section)
        {
            switch (section) {
            case TH12_ST1_BOSS1:
            case TH12_ST2_BOSS1:
            case TH12_ST3_BOSS1:
            case TH12_ST4_BOSS1:
            case TH12_ST5_BOSS1:
            case TH12_ST5_MID1:
            case TH12_ST6_BOSS1:
            case TH12_ST7_END_NS1:
            case TH12_ST7_MID1:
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
        Gui::GuiCombo mUfoSide { TH12_UFO_SIDE, TH_SIDE_SELECT };
        Gui::GuiCombo mVentra1 { TH12_VENTRA_1, TH12_VENTRA_SELECT };
        Gui::GuiCombo mVentra2 { TH12_VENTRA_2, TH12_VENTRA_SELECT };
        Gui::GuiCombo mVentra3 { TH12_VENTRA_3, TH12_VENTRA_SELECT };

        Gui::GuiSlider<int, ImGuiDataType_S32> mChapter { TH_CHAPTER, 0, 0 };
        Gui::GuiDrag<int64_t, ImGuiDataType_S64> mScore { TH_SCORE, 0, 9999999990, 10, 100000000 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mLife { TH_LIFE, 0, 9 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mLifeFragment { TH_LIFE_FRAGMENT, 0, 3 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mBomb { TH_BOMB, 0, 9 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mBombFragment { TH_BOMB_FRAGMENT, 0, 2 };
        Gui::GuiSlider<int, ImGuiDataType_S32> mPower { TH_POWER, 0, 400 };
        Gui::GuiDrag<int, ImGuiDataType_S32> mValue { TH_VALUE, 0, 999990, 10, 100000 };
        Gui::GuiDrag<int, ImGuiDataType_S32> mGraze { TH_GRAZE, 0, 999999, 1, 100000 };

        Gui::GuiCheckBox mSpPhaseA { TH12_CUSTOM_DROP };
        Gui::GuiSlider<float, ImGuiDataType_Float> mSpPhase1 { "phase1", -3.1415926f, 3.1415926f, 0.001f, 1.0f };
        Gui::GuiSlider<float, ImGuiDataType_Float> mSpPhase2 { "delta1", -3.1415926f, 3.1415926f, 0.001f, 1.0f };
        Gui::GuiCheckBox mSpPhaseB { TH12_CUSTOM_FLAME };
        Gui::GuiSlider<float, ImGuiDataType_Float> mSpPhase3 { "phase2", -3.1415926f, 3.1415926f, 0.001f, 1.0f };
        Gui::GuiSlider<float, ImGuiDataType_Float> mSpPhase4 { "delta2", -3.1415926f, 3.1415926f, 0.001f, 1.0f };

        Gui::GuiNavFocus mNavFocus { TH_STAGE, TH_MODE, TH_WARP,
            TH_MID_STAGE, TH_END_STAGE, TH_NONSPELL, TH_SPELL, TH_PHASE, TH_CHAPTER,
            TH_SCORE, TH_LIFE, TH_LIFE_FRAGMENT, TH_BOMB, TH_BOMB_FRAGMENT,
            TH_POWER, TH_VALUE, TH_GRAZE, TH12_UFO_SIDE, TH12_VENTRA_1, TH12_VENTRA_2, TH12_VENTRA_3 };

        friend class THGuiRep;
        static constexpr int mChapterSetup[7][2] {
            { 3, 2 },
            { 3, 2 },
            { 4, 3 },
            { 4, 4 },
            { 4, 3 },
            { 3, 0 },
            { 4, 4 },
        };

        int mDiffculty = 0;
    };
    class THGuiRep : public Gui::GameGuiWnd {
        THGuiRep() noexcept = default;
        SINGLETON(THGuiRep)
    public:

#ifdef THPRAC_PORTABLE
        void CheckReplay(std::span<const uint8_t> bytes)
        {
            mParamStatus = ReplayLoadParam(bytes, mRepParam, "t12r",
                THGuiPrac::mChapterSetup, th_sections_cba, th_sections_cbt);
            if (!mParamStatus) mRepParam.Reset();
        }
#else
        void CheckReplay()
        {
            uint32_t index = GetMemContent(0x4b4530, 0x5a78);
            char* repName = (char*)GetMemAddr(0x4b4530, index * 4 + 0x5a80, 0x1e0);
            std::wstring repDir(L"replay/");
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
        Gui::GuiHotKey mInGameInfo { THPRAC_INGAMEINFO, "F8", VK_F8 };

        Gui::GuiHotKey mEnemyMuteki { TH_ENEMY_MUTEKI, "U", 'U' };
#else
        HOTKEY_DEFINE(mMuteki, TH_MUTEKI, "F1", VK_F1)
        PATCH_HK(0x43837F, "01"),
        PATCH_HK(0x436d2f, "eb"),
        PATCH_HK(0x4383cb, "83c4109090")
        HOTKEY_ENDDEF();
        
        
        HOTKEY_DEFINE(mInfBombs, TH_INFBOMBS, "F3", VK_F3)
        PATCH_HK(0x422F27, "00")
        HOTKEY_ENDDEF();
        
        HOTKEY_DEFINE(mInfPower, TH_INFPOWER, "F4", VK_F4)
        PATCH_HK(0x43944B, "48")
        HOTKEY_ENDDEF();
        
        HOTKEY_DEFINE(mAutoBomb, TH_AUTOBOMB, "F6", VK_F6)
        // PATCH_HK(0x436D9B, "c6")
        EHOOK_HK(0x436d9b, 7, {
            if (*(int32_t*)(pCtx->Edi + 0xA34) == 7)
                pCtx->Eip = 0x436da8;
        })
        HOTKEY_ENDDEF();

    public:
        Gui::GuiHotKey mInfLives { TH_INFLIVES2, "F2", VK_F2,};
        HOTKEY_DEFINE(mTimeLock, TH_TIMELOCK, "F5", VK_F5)
        PATCH_HK(0x40DB71, "eb"),
        PATCH_HK(0x414A9B, "90")
        HOTKEY_ENDDEF();
        Gui::GuiHotKey mElBgm { TH_EL_BGM, "F7", VK_F7 };
        Gui::GuiHotKey mInGameInfo { THPRAC_INGAMEINFO, "F8", VK_F8 };

        HOTKEY_DEFINE(mEnemyMuteki, TH_ENEMY_MUTEKI, "U", 'U')
        PATCH_HK(0x412084, "9090"),
        PATCH_HK(0x412088, "9090")
        HOTKEY_ENDDEF();
#endif
    };

    class TH12InGameInfo : public Gui::GameGuiWnd {

        TH12InGameInfo() noexcept
        {
            SetTitle("igi");
            SetFade(0.9f, 0.9f);
            SetPosRel(425.0f / 640.0f, 338.0f / 480.0f);
            SetSizeRel(210.0f / 640.0f, 0.0f);
            SetWndFlag(ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | 
                ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | 0);
            OnLocaleChange();
        }
        SINGLETON(TH12InGameInfo)

    public:
        int32_t mMissCount;
        int32_t mBombCount;

        int32_t mRUFOCount;
        int32_t mGUFOCount;
        int32_t mBUFOCount;
        int32_t mCUFOCount;

        int32_t mRVentraCount_Get;
        int32_t mGVentraCount_Get;
        int32_t mBVentraCount_Get;

        int32_t mRVentraCount_Drop;
        int32_t mGVentraCount_Drop;
        int32_t mBVentraCount_Drop;
        int32_t mCVentraCount_Drop;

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
            int32_t cur_player_type = th12::character * 2 + th12::shot;
            int32_t diff = th12::difficulty;
#else
            int32_t cur_player_type = (*(DWORD*)(0x004B0C90)) * 2 + (*(DWORD*)(0x4B0C94));
            int32_t diff = *((int32_t*)0x4B0CA8);
#endif
            auto diff_pl = std::format("{} ({})", S(IGI_DIFF[diff]), S(IGI_PL_12[cur_player_type]));
            auto diff_pl_sz = ImGui::CalcTextSize(diff_pl.c_str());

            ImGui::SetCursorPosX(ImGui::GetWindowSize().x * 0.5f - diff_pl_sz.x * 0.5f);
            ImGui::Text(diff_pl.c_str());

            auto ufo_cnt = std::format("{}/{}/{}/{}", mRUFOCount, mGUFOCount, mBUFOCount, mCUFOCount);
            auto ufo_cnt_sz = ImGui::CalcTextSize(ufo_cnt.c_str()).x;

            ImGui::Columns(2);
            auto width1 = ImGui::GetColumnWidth(1);
            if (width1 < ufo_cnt_sz)
                ImGui::SetColumnWidth(0, ImGui::GetWindowContentRegionWidth() - ufo_cnt_sz);

            ImGui::Text(S(THPRAC_INGAMEINFO_MISS_COUNT));
            ImGui::NextColumn();
            ImGui::Text("  %9d", mMissCount);
            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_BOMB_COUNT));
            ImGui::NextColumn();
            ImGui::Text("  %9d", mBombCount);

            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_12_UFO_COUNT3));
            ImGui::NextColumn();
            ImGui::Text("  %9d", mRVentraCount_Drop + mGVentraCount_Drop + mBVentraCount_Drop + mCVentraCount_Drop);
            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_12_UFO_COUNT2));
            ImGui::NextColumn();
            ImGui::Text("  %9d", mRVentraCount_Get + mGVentraCount_Get + mBVentraCount_Get);

            auto width = ImGui::GetContentRegionAvailWidth();

            ImGui::NextColumn();
            ImGui::Text(S(THPRAC_INGAMEINFO_12_UFO_COUNT1));
            ImGui::NextColumn();
            if (ufo_cnt_sz * 0.5 < width)
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width * 0.5f - ufo_cnt_sz * 0.5f);
            ImGui::TextColored({ 1.0f, 0.5f, 0.5f, 1.0f }, "%d", mRUFOCount);
            ImGui::SameLine(0.0f,0.0f);
            ImGui::Text("/");
            ImGui::SameLine(0.0f,0.0f);
            ImGui::TextColored({ 0.5f, 1.0f, 0.5f, 1.0f }, "%d", mGUFOCount);
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::Text("/");
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::TextColored({ 0.5f, 0.75f, 1.0f, 1.0f }, "%d", mBUFOCount);
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::Text("/");
            ImGui::SameLine(0.0f, 0.0f);
            if (g_adv_igi_options.th12_chromatic_ufo) {
                float r, g, b;
                static float h = 0.0f;
                h += 0.016f;
                ImGui::ColorConvertHSVtoRGB(h, 0.5f, 1.0f, r, g, b);
                ImGui::TextColored({ r, g, b, 1.0f }, "%d", mCUFOCount);
            }else{
                ImGui::Text("%d", mCUFOCount);
            }
        }

        virtual void OnPreUpdate() override
        {
#ifdef THPRAC_PORTABLE
            if (gameVisible) GameUpdateInner(12);
            if (*THOverlay::singleton().mInGameInfo && gameVisible) {
#else
            if (*(DWORD*)(0x004B4514)) {
                GameUpdateInner(12);
            } else {
            }
            if (*(THOverlay::singleton().mInGameInfo) && player) {
#endif
                SetPosRel(425.0f / 640.0f, 338.0f / 480.0f);
                SetSizeRel(210.0f / 640.0f, 0.0f);
                Open();
            } else {
                Close();
            }
        }

    public:
    };

    
#ifdef THPRAC_PORTABLE
    float g_bossMoveDownRange = BOSS_MOVE_DOWN_RANGE_INIT;
#else
    EHOOK_ST(th12_all_clear_bonus_1, 0x420a9b, 7, {
        pCtx->Eip = 0x420acd;
    });
    EHOOK_ST(th12_all_clear_bonus_2, 0x420bc2, 4, {
        if (GetMemContent(MODEFLAGS) & 0x10) {
            pCtx->Eip = 0x420aa4;
        } else if (GetMemContent(0x4b44e8, 0x74) && GetMemContent(REPLAY_MGR_PTR, 0x1c, 0xa) & 1) {
            pCtx->Eip = 0x420ac3;
        }
    });
    EHOOK_ST(th12_all_clear_bonus_3, 0x420c6b, 4, {
        if (GetMemContent(MODEFLAGS) & 0x10) {
            pCtx->Eip = 0x420aa4;
        } else if (GetMemContent(0x4b44e8, 0x74) && GetMemContent(REPLAY_MGR_PTR, 0x1c, 0xa) & 1) {
            pCtx->Eip = 0x420ac3;
        }
    });
    EHOOK_ST(th12_master_disable2, 0x40DF33,6,
    {
        *(DWORD*)(pCtx->Esi + 0x00018F9C) = 0;
    });

    EHOOK_ST(th12_st6sp1_arg, 0x41A06F, 4,
    {
            DWORD stage = GetMemContent(STAGE_NUM);
            if (stage == 6)
            {
                float cur_val = *(float*)(pCtx->Esp + 0x4);
                DWORD p_ecl = *(DWORD*)(pCtx->Esp + 0xC);
                DWORD p_ecl_begin = GetMemContent(0x4b43dc, 0x64, 0xC);
                switch (p_ecl - p_ecl_begin)
                {
                case 0xA958:
                    g_st6sp1_args[0] = cur_val;
                    break;
                case 0xADE0:
                    g_st6sp1_args[1] = cur_val;
                    break;
                case 0xA018:
                    g_st6sp1_args[2] = cur_val;
                    break;
                case 0xA4D0:
                    g_st6sp1_args[3] = cur_val;
                    break;
                default:
                    break;
                }
            }
    });

    float g_bossMoveDownRange = BOSS_MOVE_DOWN_RANGE_INIT;
    EHOOK_ST(th12_bossmovedown, 0x00417562, 5, {
        float* y_pos = (float*)(pCtx->Ebx + 0x15F8);
        float* y_range = (float*)(pCtx->Ebx + 0x1600);
        float y_max = (*y_pos) + (*y_range) * 0.5f;
        float y_min2 = y_max - (*y_range) * (1.0f - g_bossMoveDownRange);
        *y_pos = (y_max + y_min2) * 0.5f;
        *y_range = (y_max - y_min2);
    });
    EHOOK_ST(th12_laser_hit_test, 0x437a80, 1,
        {
            if (!g_show_bullet_hitbox)
                return;
            bool is_prac = ((*(byte*)(0x4B0CE0) == 0x10));
            bool is_rep = false;
            if (*(DWORD*)(0x4B4518)) {
                is_rep = (*(DWORD*)(*(DWORD*)(0x4B4518) + 0x10) == 1);
            }
            if (is_prac || is_rep) {
                float height, angle, width;
                width = *(float*)(pCtx->Esp + 0xC);
                height = *(float*)(pCtx->Esp + 0x8);
                angle = *(float*)(pCtx->Esp + 0x4);
                ImVec2 pos_tail = *(ImVec2*)(pCtx->Eax);
                auto Multiply = [](ImVec2 a, ImVec2 b) -> ImVec2 {
                    return { a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x };
                };
                auto Add = [](ImVec2 a, ImVec2 b) -> ImVec2 {
                    return { a.x + b.x, a.y + b.y };
                };
                auto GetClientFromStage = [](ImVec2 stage) -> ImVec2 {
                    float x = stage.x;
                    float y = stage.y;

                    y = y * 2.0f + 32.0f;
                    x = x * 2.0f + 448.0f;
                    ImGuiIO& io = ImGui::GetIO();
                    return { x * io.DisplaySize.x / 1280.0f, y * io.DisplaySize.y / 960.0f };
                };
                ImVec2 hit_pl = *(ImVec2*)(*(DWORD*)(0x4B4514) + 0x9E4);
                ImVec2 hit_pl_conved = { hit_pl.x * 1.0f, hit_pl.y * 1.0f };
                ImVec2 posA = { width + hit_pl_conved.x, -(height * 0.5f + hit_pl_conved.y) };
                ImVec2 posB = { width + hit_pl_conved.x, height * 0.5f + hit_pl_conved.y };
                ImVec2 posC = { -hit_pl_conved.x, -(height * 0.5f + hit_pl_conved.y) };
                ImVec2 posD = { -hit_pl_conved.x, height * 0.5f + hit_pl_conved.y };
                ImVec2 rotation = { cosf(angle), sinf(angle) };
                posA = Multiply(posA, rotation);
                posB = Multiply(posB, rotation);
                posC = Multiply(posC, rotation);
                posD = Multiply(posD, rotation);
                posA = GetClientFromStage(Add(posA, pos_tail));
                posB = GetClientFromStage(Add(posB, pos_tail));
                posC = GetClientFromStage(Add(posC, pos_tail));
                posD = GetClientFromStage(Add(posD, pos_tail));
                g_th12_laser_hit_draw_vec.push_back({ posA, posB, posD, posC });
            }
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
            th12_master_disable2.Setup();
            th12_master_disable2.Toggle(g_adv_igi_options.disable_master_autoly);
        }
        void FpsInit()
        {
            if ((mOptCtx.vpatch_base = (uintptr_t)GetModuleHandleW(L"openinputlagpatch.dll")) != NULL) {
                OILPInit(mOptCtx);
            } else if ((mOptCtx.vpatch_base = (uintptr_t)GetModuleHandleW(L"vpatch_th12.dll")) != NULL) {
                uint64_t hash[2];
                CalcFileHash(L"vpatch_th12.dll", hash);
                if (hash[0] != 666604866657820391ll || hash[1] != 18391463919001639953ll)
                    mOptCtx.fps_status = -1;
                else if (*(int32_t*)(mOptCtx.vpatch_base + 0x1b024) == 0) {
                    mOptCtx.fps_status = 2;
                    mOptCtx.fps = *(int32_t*)(mOptCtx.vpatch_base + 0x1b034);
                }
            } else if (*(uint8_t*)0x4cead3 == 3) {
                mOptCtx.fps_status = 1;

                DWORD oldProtect;
                VirtualProtect((void*)0x45044e, 4, PAGE_EXECUTE_READWRITE, &oldProtect);
                *(double**)0x45044e = &mOptCtx.fps_dbl;
                VirtualProtect((void*)0x45044e, 4, oldProtect, &oldProtect);
            } else
                mOptCtx.fps_status = 0;
        }
        void FpsSet()
        {
            if (mOptCtx.fps_status == 3) {
                mOptCtx.oilp_set_game_fps(mOptCtx.fps);
                mOptCtx.oilp_set_replay_skip_fps(mOptCtx.fps_replay_fast);
                mOptCtx.oilp_set_replay_slow_fps(mOptCtx.fps_replay_slow);
            }else if (mOptCtx.fps_status == 1) {
                mOptCtx.fps_dbl = 1.0 / (double)mOptCtx.fps;
            } else if (mOptCtx.fps_status == 2) {
                *(int32_t*)(mOptCtx.vpatch_base + 0x18abc) = mOptCtx.fps;
                *(int32_t*)(mOptCtx.vpatch_base + 0x1b034) = mOptCtx.fps;
            }
        }
        void GameplayInit()
        {
            th12_all_clear_bonus_1.Setup();
            th12_all_clear_bonus_2.Setup();
            th12_all_clear_bonus_3.Setup();
        }
        void GameplaySet()
        {
            th12_all_clear_bonus_1.Toggle(mOptCtx.all_clear_bonus);
            th12_all_clear_bonus_2.Toggle(mOptCtx.all_clear_bonus);
            th12_all_clear_bonus_3.Toggle(mOptCtx.all_clear_bonus);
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
        }

    public:
        void FpsUpd()
        {
#ifdef THPRAC_PORTABLE
            FPSHelper(mOptCtx, THGuiRep::singleton().mRepStatus, true, false,
                [](int32_t fps) { Sdl::interval = 1.0 / std::max(1, fps); });
#endif
        }
#else
            GameplayInit();
            MasterDisableInit();
            th12_st6sp1_arg.Setup();
            th12_bossmovedown.Setup();
            th12_laser_hit_test.Setup();
        }

    public:
#endif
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
            SetTitle(S(TH_SPELL_PRAC));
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
                    th12_bossmovedown.Toggle(forceBossMoveDown);
                }
#endif
                ImGui::SameLine();
                HelpMarker(S(TH_BOSS_FORCE_MOVE_DOWN_DESC));
                ImGui::SetNextItemWidth(180.0f);
                if (ImGui::DragFloat(S(TH_BOSS_FORCE_MOVE_DOWN_RANGE), &g_bossMoveDownRange, 0.002f, 0.0f, 1.0f))
                    g_bossMoveDownRange = std::clamp(g_bossMoveDownRange, 0.0f, 1.0f);
                ImGui::Checkbox(S(THPRAC_INGAMEINFO_12_UFO_SUPER_ULTRA_CHROMATIC_INFO_PRO), &g_adv_igi_options.th12_chromatic_ufo);

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH_DISABLE_MASTER), &g_adv_igi_options.disable_master_autoly);
#else
                if (ImGui::Checkbox(S(TH_DISABLE_MASTER), &g_adv_igi_options.disable_master_autoly)) {
                    th12_master_disable2.Toggle(g_adv_igi_options.disable_master_autoly);
                }
#endif
                ImGui::SameLine();
                HelpMarker(S(TH_DISABLE_MASTER_DESC));
                ImGui::Checkbox(S(TH_ENABLE_LOCK_TIMER), &g_adv_igi_options.enable_lock_timer_autoly);

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox("show laser hitbox(only practice mode)", &g_show_bullet_hitbox);
#else
                if (ImGui::Checkbox("show laser hitbox(only practice mode)", &g_show_bullet_hitbox))
                {
                    th12_laser_hit_test.Toggle(g_show_bullet_hitbox);
                }
#endif

#ifdef THPRAC_PORTABLE
                ImGui::Checkbox(S(TH12_SHOW_ST6SP1_VALUE), &g_st6sp1_testargs);
#else
                if (ImGui::Checkbox(S(TH12_SHOW_ST6SP1_VALUE), &g_st6sp1_testargs)) {
                    th12_st6sp1_arg.Toggle(g_st6sp1_testargs);
                }
#endif
                if (g_st6sp1_testargs)
                {
                    ImGui::Text("%3.2f %3.2f %3.2f %3.2f", 
                        g_st6sp1_args[0], g_st6sp1_args[1] - g_st6sp1_args[0], 
                        g_st6sp1_args[2], g_st6sp1_args[3] - g_st6sp1_args[2]);
                    if (ImGui::Button(S(TH12_COPY_PHASE))) {
                        ImGui::SetClipboardText(
                            std::format("({},{},{},{})", 
                                g_st6sp1_args[0], g_st6sp1_args[1] - g_st6sp1_args[0],
                                g_st6sp1_args[2], g_st6sp1_args[3] - g_st6sp1_args[2]).c_str());
                    }
                }

#ifdef THPRAC_PORTABLE
                GameplayOpt(mOptCtx);
#else
                if (GameplayOpt(mOptCtx))
                    GameplaySet();
#endif
                EndOptGroup();
            }
            SSS::SSS_UI(12);
            InGameReactionTestOpt();
            AboutOpt();
            ImGui::EndChild();
            ImGui::SetWindowFocus();
        }

        adv_opt_ctx mOptCtx;
    };

    void ECLJump(ECLHelper& ecl, unsigned int start, unsigned int ecl_time, int length)
    {
        ecl.SetPos(start);
        ecl << ecl_time << 0x0018000C << 0x02ff0000 << 0x00000000 << length << 0;
    }
    void ECLJumpEx(ECLHelper& ecl, unsigned int start, unsigned int dest, int at_frame, int ecl_time = 0)
    {
        ecl.SetPos(start);
        ecl << ecl_time << 0x0018000C << 0x02ff0000 << 0x00000000 << dest - start << at_frame;
    }
    void ECLSetHealth(ECLHelper& ecl, unsigned int start, unsigned int ecl_time, int health)
    {
        ecl.SetPos(start);
        ecl << ecl_time << 0x0014019b << 0x01ff0000 << 0x00000000 << health;
    }
    void ECLCallSub(ECLHelper& ecl, unsigned int start, unsigned int ecl_time, unsigned int sub_length, const char* sub)
    {
        ecl.SetPos(start);
        ecl << ecl_time << 0x000b << sub_length + 0x14 << 0x01ff0000 << 0x00000000 << sub_length;
        for (unsigned int i = 0; i < sub_length; i++)
            ecl << (int8_t)sub[i];
    }
    THPRAC_NOINLINE void THStageWarp(ECLHelper& ecl, int stage, int portion)
    {
        if (stage == 1) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ecl << pair{0x12f6c, (int16_t)0} << pair{0x12fb8, (int16_t)0};
                ECLJumpEx(ecl, 0x133d4, 0x1346c, 60, 90);
                break;
            case 3:
                ecl << pair{0x12f6c, (int16_t)0} << pair{0x12fb8, (int16_t)0};
                ECLJumpEx(ecl, 0x133d4, 0x13548, 60, 90);
                break;
            case 4:
                ecl << pair{0x12f6c, (int16_t)0} << pair{0x12fb8, (int16_t)0};
                ECLJumpEx(ecl, 0x133d4, 0x1369c, 60, 90);
                break;
            case 5:
                ecl << pair{0x12f6c, (int16_t)0} << pair{0x12fb8, (int16_t)0};
                ECLJumpEx(ecl, 0x133d4, 0x136ec, 60, 90);
                break;
            default:
                break;
            }
        } else if (stage == 2) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJumpEx(ecl, 0x13108, 0x131b4, 60, 90);
                break;
            case 3:
                ECLJumpEx(ecl, 0x13108, 0x1323c, 60, 90);
                break;
            case 4:
                ECLJumpEx(ecl, 0x13108, 0x132e8, 60, 90);
                break;
            case 5:
                ECLJumpEx(ecl, 0x13108, 0x13360, 60, 90);
                break;
            default:
                break;
            }
        } else if (stage == 3) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJumpEx(ecl, 0x16864, 0x168dc, 60, 90);
                break;
            case 3:
                ECLJumpEx(ecl, 0x16864, 0x16910, 60, 90);
                break;
            case 4:
                ECLJumpEx(ecl, 0x16864, 0x16944, 60, 90);
                break;
            case 5:
                ECLJumpEx(ecl, 0x16864, 0x169ac, 60);
                ECLJumpEx(ecl, 0x10548, 0x1226c, 0);
                ECLJumpEx(ecl, 0x1227c, 0x1241c, 0);
                ecl << pair{0x12470, (int16_t)0} << pair{0x124dc, (int16_t)0};
                ecl.SetPos(0x12654);
                ecl << 0 << 0x001001a3 << 0x00ff0000 << 0
                    << 0 << 0x0014019c << 0x01ff0000 << 0 << -1
                    << 0 << 0x00100001 << 0x00ff0000 << 0;
                break;
            case 6:
                ECLJumpEx(ecl, 0x16864, 0x16a30, 60, 90);
                break;
            case 7:
                ECLJumpEx(ecl, 0x16864, 0x16a64, 60, 90);
                break;
            default:
                break;
            }
        } else if (stage == 4) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJumpEx(ecl, 0x13800, 0x13868, 0, 90);
                break;
            case 3:
                ECLJumpEx(ecl, 0x13800, 0x1389c, 0, 90);
                break;
            case 4:
                ECLJumpEx(ecl, 0x13800, 0x138d0, 0, 0);
                break;
            case 5:
                ECLJumpEx(ecl, 0x13800, 0x13948, 0, 90);
                break;
            case 6:
                ECLJumpEx(ecl, 0x13800, 0x1397c, 0, 90);
                break;
            case 7:
                ECLJumpEx(ecl, 0x13800, 0x139b0, 0, 90);
                break;
            case 8:
                if (thPracParam.phase == 1) {
                    ECLJumpEx(ecl, 0x12B10, 0x12110, 0, 0);
                }
                ECLJumpEx(ecl, 0x13800, 0x139e4, 0, 90);
                break;
            default:
                break;
            }
        } else if (stage == 5) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJumpEx(ecl, 0x158c0, 0x15938, 60, 90);
                break;
            case 3:
                ECLJumpEx(ecl, 0x158c0, 0x1596c, 60, 90);
                break;
            case 4:
                ECLJumpEx(ecl, 0x158c0, 0x159a0, 60, 90);
                break;
            case 5:
                ECLJumpEx(ecl, 0x158c0, 0x15a3c, 181, 90);
                break;
            case 6:
                if (thPracParam.phase == 1) {
                    ECLJumpEx(ecl, 0x14214, 0x134F4, 0, 0);
                    ECLJumpEx(ecl, 0x1224C, 0x134F4, 0, 0);
                    ECLJumpEx(ecl, 0x158c0, 0x15a80, 181, 0);
                } else {
                    ECLJumpEx(ecl, 0x158c0, 0x15a80, 181, 90);
                }
                break;
            case 7:
                ECLJumpEx(ecl, 0x158c0, 0x15ab4, 181, 90);
                break;
            default:
                break;
            }
        } else if (stage == 6) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJumpEx(ecl, 0x1a3c0, 0x1a438, 60, 90);
                break;
            case 3:
                ECLJumpEx(ecl, 0x1a3c0, 0x1a46c, 60, 90);
                break;
            default:
                break;
            }
        } else if (stage == 7) {
            switch (portion) {
            case 1:
                break;
            case 2:
                ECLJumpEx(ecl, 0xdb14, 0xdb8c, 60, 90);
                break;
            case 3:
                ECLJumpEx(ecl, 0xdb14, 0xdbc0, 60, 90);
                break;
            case 4:
                ECLJumpEx(ecl, 0xdb14, 0xdbf4, 60, 90);
                break;
            case 5:
                ECLJumpEx(ecl, 0xdb14, 0xdc8c, 60, 90);
                break;
            case 6:
                ECLJumpEx(ecl, 0xdb14, 0xdcc0, 60, 90);
                break;
            case 7:
                ECLJumpEx(ecl, 0xdb14, 0xdcf4, 60, 90);
                break;
            case 8:
                ECLJumpEx(ecl, 0xdb14, 0xdd28, 60, 90);
                break;
            default:
                break;
            }
        }
    }
    THPRAC_NOINLINE void THPatch(ECLHelper& ecl, th_sections_t section)
    {
        auto nue = [&]() {
            ECLJumpEx(ecl, 0xdb14, 0xdd80, 71);
            ecl.SetFile(2);
            ecl << pair{0x774, 60} << pair{0x7e0, 60}; // Invincible Frame & Wait Time
            ecl << pair{0x790, (int16_t)0x0}; // Skip Teleportation
            ECLJumpEx(ecl, 0x7fc, 0x8b8, 2); // Skip Animation
            ecl.SetPos(0x6f0);
            ecl << 0 << 0x00300106 << 0x02ff0000 << 0 << 0 << 0; // Change Sprite
            ecl.SetPos(0x7a4);
            ecl << 0 << 0x002c012d << 0x04ff0000 << 0 << 60 << 4 << 0 << 0x42c00000; // Move 301
        };

        switch (section) {
        case THPrac::TH12::TH12_ST1_MID1:
            ECLJumpEx(ecl, 0x133b0, 0x13658, 59);
            break;
        case THPrac::TH12::TH12_ST1_MID2:
            ECLJumpEx(ecl, 0x133b0, 0x13658, 59);
            ecl << pair{0x0c820, 0x0fa0};
            ecl << pair{0x0c8bc, 0x14b4};
            ECLJumpEx(ecl, 0xcde8, 0xce40, 0);
            ecl << pair{0x0ccfc, (int16_t)0x0};
            ecl << pair{0x0ce74, 60};
            break;
        case THPrac::TH12::TH12_ST1_MID3:
            ECLJumpEx(ecl, 0x133b0, 0x13658, 59);
            ecl << pair{0x0c820, 0x0fa0};
            ecl << pair{0x0c8bc, 0x14b4};
            ECLJumpEx(ecl, 0xcde8, 0xce40, 0);
            ecl << pair{0x0ccfc, (int16_t)0x0};
            ecl << pair{0x0ce74, 60};

            ECLSetHealth(ecl, 0x0ce74, 60, 0x514);
            ecl << pair{0x0ce7a, (int16_t)0x20};
            ecl << pair{0xce94, 9999};
            break;
        case THPrac::TH12::TH12_ST1_BOSS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x133b0, 0x13788, 59);
            else
                ECLJumpEx(ecl, 0x133b0, 0x137ac, 59);
            break;
        case THPrac::TH12::TH12_ST1_BOSS2:
            ECLJumpEx(ecl, 0x133b0, 0x137ac, 59);
            ecl << pair{0x0ae0, 0x5dc};
            ecl << pair{0xcec, 60};
            break;
        case THPrac::TH12::TH12_ST1_BOSS3:
            ECLJumpEx(ecl, 0x133b0, 0x137ac, 59);
            ecl << pair{0x0be4, (int8_t)0x32};
            ECLJumpEx(ecl, 0x190c, 0x1978, 0);
            ecl << pair{0x17e4, (int16_t)0x0} << pair{0x197c, (int16_t)0x0};
            ecl.SetPos(0xb4c);
            ecl << 0.0f << 128.0f << 280.0f << 256.0f;
            break;
        case THPrac::TH12::TH12_ST1_BOSS4:
            ECLJumpEx(ecl, 0x133b0, 0x137ac, 59);
            ecl << pair{0x0be4, (int8_t)0x32};
            ECLJumpEx(ecl, 0x190c, 0x1978, 0);
            ecl << pair{0x17e4, (int16_t)0x0};
            ecl << pair{0x162c, 0x4b0};
            ecl << pair{0x1640, 0x3e8};
            ecl.SetPos(0xb4c);
            ecl << 0.0f << 128.0f << 280.0f << 256.0f;
            break;
        case THPrac::TH12::TH12_ST2_MID1:
            ECLJumpEx(ecl, 0x13108, 0x132a4, 59);
            break;
        case THPrac::TH12::TH12_ST2_MID2:
            ECLJumpEx(ecl, 0x13108, 0x132a4, 59);
            ecl.SetPos(0x09ea4);
            ecl << 0 << 0x0014019f << 0x01ff0000 << 0 << 60;
            ECLSetHealth(ecl, 0x09ed8, 60, 1350);
            ecl << pair{0x9eb8, 60};
            break;
        case THPrac::TH12::TH12_ST2_BOSS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x13108, 0x134d8, 59);
            else
                ECLJumpEx(ecl, 0x13108, 0x134fc, 59);
            break;
        case THPrac::TH12::TH12_ST2_BOSS2:
            ECLJumpEx(ecl, 0x13108, 0x134fc, 59);
            ecl << pair{0x0d18, 0x44c};
            ecl << pair{0xeac, 60};
            break;
        case THPrac::TH12::TH12_ST2_BOSS3:
            ECLJumpEx(ecl, 0x13108, 0x134fc, 59);
            ecl << pair{0x0df4, (int8_t)0x32};
            ECLJumpEx(ecl, 0x1268, 0x12d4, 0);
            ecl << pair{0x1188, (int16_t)0x0} << pair{0x12d8, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST2_BOSS4:
            ECLJumpEx(ecl, 0x13108, 0x134fc, 59);
            ecl << pair{0x0df4, (int8_t)0x32};
            ECLJumpEx(ecl, 0x1268, 0x12d4, 0);
            ecl << pair{0x1188, (int16_t)0x0};
            ecl << pair{0x0fe4, 0x6a4};
            break;
        case THPrac::TH12::TH12_ST2_BOSS5:
            ECLJumpEx(ecl, 0x13108, 0x134fc, 59);
            ecl << pair{0xdec, 0xc} << pair(0xdf4, 'draC') << pair{0xdf8, 0x00000033};
            ECLJumpEx(ecl, 0x32e8, 0x3340, 0);
            ECLJumpEx(ecl, 0x34dc, 0x3518, 0);
            ecl << pair{0x35b4, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST3_MID1:
            ECLJumpEx(ecl, 0x16864, 0x169ac, 59);
            break;
        case THPrac::TH12::TH12_ST3_MID2:
            ECLJumpEx(ecl, 0x16864, 0x169ac, 59);
            ecl << pair{0x1047c, 0x6a0};
            ECLJumpEx(ecl, 0x10930, 0x10988, 0);
            ECLJumpEx(ecl, 0x1099c, 0x109c0, 0);
            ecl << pair{0x10998, 60};
            ecl << pair{0x108a0, 60};
            ecl << pair{0x108b4, (int16_t)0x0};
            ecl << pair{0x1086c, (int16_t)0x0} << pair{0x10a5c, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST3_BOSS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x16864, 0x16a98, 59);
            else
                ECLJumpEx(ecl, 0x16864, 0x16abc, 59);
            break;
        case THPrac::TH12::TH12_ST3_BOSS2:
            ECLJumpEx(ecl, 0x16864, 0x16abc, 59);
            ecl << pair{0x0bec, 0x6a4};
            ecl << pair{0xdac, 60};
            break;
        case THPrac::TH12::TH12_ST3_BOSS3:
            ECLJumpEx(ecl, 0x16864, 0x16abc, 59);
            ecl << pair{0x0cc8, (int8_t)0x32};
            ECLJumpEx(ecl, 0x27f0, 0x285c, 0);
            ecl << pair{0x2710, (int16_t)0x0} << pair{0x28a0, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST3_BOSS4:
            ECLJumpEx(ecl, 0x16864, 0x16abc, 59);
            ecl << pair{0x0cc8, (int8_t)0x32};
            ECLJumpEx(ecl, 0x27f0, 0x285c, 0);
            ecl << pair{0x2710, (int16_t)0x0};
            ecl << pair{0x256c, 0x7d0};
            break;
        case THPrac::TH12::TH12_ST3_BOSS5:
            ECLJumpEx(ecl, 0x16864, 0x16abc, 59);
            ecl << pair{0x0cc8, (int8_t)0x33};
            ECLJumpEx(ecl, 0x40b0, 0x411c, 0);
            ecl << pair{0x3fd0, (int16_t)0x0} << pair{0x4140, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST3_BOSS6:
            ECLJumpEx(ecl, 0x16864, 0x16abc, 59);
            ecl << pair{0x0cc8, (int8_t)0x33};
            ECLJumpEx(ecl, 0x40b0, 0x411c, 0);
            ecl << pair{0x3fd0, (int16_t)0x0};
            ecl << pair{0x3e2c, 0x9c4};
            break;
        case THPrac::TH12::TH12_ST4_MID1:
            ECLJumpEx(ecl, 0x13800, 0x13904, 0);
            break;
        case THPrac::TH12::TH12_ST4_BOSS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x13800, 0x13a4c, 119);
            else
                ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            break;
        case THPrac::TH12::TH12_ST4_BOSS2:
            ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            ecl << pair{0x34d4, 0x708};
            ecl << pair{0x3694, 60};
            break;
        case THPrac::TH12::TH12_ST4_BOSS3:
            ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            ecl << pair{0x35b0, (int8_t)0x32};
            ECLJumpEx(ecl, 0x4020, 0x408c, 0);
            ecl << pair{0x3f40, (int16_t)0x0} << pair{0x40d0, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST4_BOSS4:
            ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            ecl << pair{0x35b0, (int8_t)0x32};
            ECLJumpEx(ecl, 0x4020, 0x408c, 0);
            ecl << pair{0x3f40, (int16_t)0x0};
            ecl << pair{0x3d9c, 0x834};
            break;
        case THPrac::TH12::TH12_ST4_BOSS5:
            ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            ecl << pair{0x35b0, (int8_t)0x33};
            ECLJumpEx(ecl, 0x5178, 0x51e4, 0);
            ecl << pair{0x507c, (int16_t)0x0} << pair{0x5228, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST4_BOSS6:
            ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            ecl << pair{0x35b0, (int8_t)0x33};
            ECLJumpEx(ecl, 0x5178, 0x51e4, 0);
            ecl << pair{0x507c, (int16_t)0x0};
            ecl << pair{0x4ec4, 0x835};
            ecl << pair{0x4ed8, 0x835};
            break;
        case THPrac::TH12::TH12_ST4_BOSS7:
            ECLJumpEx(ecl, 0x13800, 0x13a70, 119);
            ecl << pair{0x35a8, 0xc} << pair(0x35b0, 'draC') << pair{0x35b4, 0x00000034};
            ECLJumpEx(ecl, 0x86c4, 0x8730, 0);
            ECLJumpEx(ecl, 0x8798, 0x87d8, 0);
            ecl << pair{0x8760, 20};
            ecl << pair{0x8614, (int16_t)0x0} << pair{0x8774, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST5_MID1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x158c0, 0x159d4, 179);
            else {
                ECLJumpEx(ecl, 0x158c0, 0x159e8, 179);
                ecl << pair{0xd6ac, (int16_t)0x0} << pair{0xd8b8, (int16_t)0x0};
                ecl << pair{0xd6f0, 60};
            }
            break;
        case THPrac::TH12::TH12_ST5_MID2:
            ECLJumpEx(ecl, 0x158c0, 0x159e8, 179);
            ecl << pair{0xd6ac, (int16_t)0x0};
            ecl << pair{0xd6f0, 60};
            ecl << pair{0x0d7d4, 0x7d0};
            switch (thPracParam.phase) {
            default:
            case 0:
                break;
            case 1:
                ecl << pair { 0xdd54, (int16_t)442 };
                break;
            }
            break;
        case THPrac::TH12::TH12_ST5_BOSS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x158c0, 0x15ae8, 190);
            else
                ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            break;
        case THPrac::TH12::TH12_ST5_BOSS2:
            ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            ecl << pair{0x0b00, 0x7d0};
            ecl << pair{0xcec, 60};
            break;
        case THPrac::TH12::TH12_ST5_BOSS3:
            ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            ecl << pair{0x0bf0, (int8_t)0x32};
            ECLJumpEx(ecl, 0x1fbc, 0x2028, 0);
            ecl << pair{0x1edc, (int16_t)0x0} << pair{0x206c, (int16_t)0x0};
            ecl << pair{0xb20, 0x43000000};

            ecl << pair(0x1f04, 2640 - 120);
            break;
        case THPrac::TH12::TH12_ST5_BOSS4:
            ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            ecl << pair{0x0bf0, (int8_t)0x32};
            ECLJumpEx(ecl, 0x1fbc, 0x2028, 0);
            ecl << pair{0x1edc, (int16_t)0x0};
            ecl << pair{0x1d38, 0x7d0};
            break;
        case THPrac::TH12::TH12_ST5_BOSS5:
            ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            ecl << pair{0x0bf0, (int8_t)0x33};
            ECLJumpEx(ecl, 0x35c0, 0x362c, 0);
            ecl << pair{0x3498, (int16_t)0x0} << pair{0x3670, (int16_t)0x0};
            ecl << pair{0xb20, 0x43000000};

            ecl << pair(0x34c0, 2400 - 90) << pair(0x34ec, 2400 - 90);
            break;
        case THPrac::TH12::TH12_ST5_BOSS6:
            ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            ecl << pair{0x0bf0, (int8_t)0x33};
            ECLJumpEx(ecl, 0x35c0, 0x362c, 0);
            ecl << pair{0x3498, (int16_t)0x0};
            ecl << pair{0x32e0, 0x76c};
            ecl << pair{0x32f4, 0x514};
            break;
        case THPrac::TH12::TH12_ST5_BOSS7:
            ECLJumpEx(ecl, 0x158c0, 0x15b0c, 190);
            ecl << pair{0x0bf0, (int8_t)0x34};
            ECLJumpEx(ecl, 0x412c, 0x4198, 0);
            ecl << pair{0x4078, (int16_t)0x0} << pair{0x41bc, (int16_t)0x0};
            switch (thPracParam.phase)
            {
            default:
            case 0:
                break;
            case 1:
                ECLJumpEx(ecl, 0x9B14, 0x9900, 120);
                break;
            case 2:
                ECLJumpEx(ecl, 0x9900, 0x9B14, 120);
                break;
            }
            break;
        case THPrac::TH12::TH12_ST6_MID1:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a4a0, 60);
            break;
        case THPrac::TH12::TH12_ST6_BOSS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0x1a3c0, 0x1a4e4, 59);
            else
                ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            break;
        case THPrac::TH12::TH12_ST6_BOSS2:
            if (thPracParam.sp_phase)
            {
                auto WrapAngle = [](float a) -> float {
                    while (a > 3.1415926f)
                        a -= 2 * 3.1415926f;
                    while (a < -3.1415926f)
                        a += 2 * 3.1415926f;
                    return a;
                };
                if (thPracParam.sp_phase & 1) {
                    ecl << pair { 0xA958 + 0x8, (int16_t)0 };
                    ecl << pair { 0xA958 + 0x10, thPracParam.phase1 };

                    ecl << pair { 0xADE0 + 0x8, (int16_t)0 };
                    ecl << pair { 0xADE0 + 0x10, WrapAngle(thPracParam.phase1 + thPracParam.phase2) };
                }
                if (thPracParam.sp_phase & 2) {
                    ecl << pair { 0xA018 + 0x8, (int16_t)0 };
                    ecl << pair { 0xA018 + 0x10, thPracParam.phase3 };

                    ecl << pair { 0xA4D0 + 0x8, (int16_t)0 };
                    ecl << pair { 0xA4D0 + 0x10, WrapAngle(thPracParam.phase3 + thPracParam.phase4) };
                }
            }
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x968, 0x898};
            ecl << pair{0xb10, 60};
            break;
        case THPrac::TH12::TH12_ST6_BOSS3:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x32};
            ECLJumpEx(ecl, 0x29f0, 0x2a5c, 0);
            ecl << pair{0x2910, (int16_t)0x0};
            ecl << pair{0x298c, 60};
            ECLJumpEx(ecl, 0x2a9c, 0x2af0, 0);
            break;
        case THPrac::TH12::TH12_ST6_BOSS4:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x32};
            ECLJumpEx(ecl, 0x29f0, 0x2a5c, 0);
            ecl << pair{0x2910, (int16_t)0x0};
            ecl << pair{0x298c, 60};
            ECLJumpEx(ecl, 0x2a9c, 0x2b04, 0); // Changed

            ECLSetHealth(ecl, 0x2d04, 0x0, 0x960);
            ecl << pair{0x2d18, 9999};
            break;
        case THPrac::TH12::TH12_ST6_BOSS5:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x33};
            ECLJumpEx(ecl, 0x42e0, 0x4798, 0);
            ecl << pair{0x41e8, (int16_t)0x0} << pair{0x420c, (int16_t)0x0};
            ecl << pair{0x428c, 0};
            break;
        case THPrac::TH12::TH12_ST6_BOSS6:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x33};
            ECLJumpEx(ecl, 0x42e0, 0x47ac, 0); // Changed
            ecl << pair{0x41e8, (int16_t)0x0} << pair{0x420c, (int16_t)0x0};
            ecl << pair{0x428c, 0};

            ecl << pair{0x3f54, 0x9c4};
            break;
        case THPrac::TH12::TH12_ST6_BOSS7:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x34};
            ECLJumpEx(ecl, 0x6378, 0x6830, 0);
            ecl << pair{0x6280, (int16_t)0x0} << pair{0x62a4, (int16_t)0x0};
            ecl << pair{0x6324, 0};
            break;
        case THPrac::TH12::TH12_ST6_BOSS8:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x34};
            ECLJumpEx(ecl, 0x6378, 0x6844, 0); // Changed
            ecl << pair{0x6280, (int16_t)0x0} << pair{0x62a4, (int16_t)0x0};
            ecl << pair{0x6324, 0};

            ecl << pair{0x5fd8, 0x1388};

            switch (thPracParam.phase) {
            default:
            case 0:
                break;
            case 1:
                ECLJumpEx(ecl, 0xd264, 0xd294, 120);
                ecl << pair { 0xd508, (int16_t)0x0 };

                ecl << pair { 0x0ec0c, 0x0 };
                ecl << pair { 0x10188, 0x0 };
                break;
            case 2:
                ECLJumpEx(ecl, 0xd264, 0xd294, 120);
                ecl << pair { 0xd508, (int16_t)0x0 };

                ecl << pair { 0x0ec0c, 0x0 };
                ecl << pair { 0x0f468, 0x0 };
                ecl << pair { 0x10188, 0x0 };
                break;
            case 3:
                ECLJumpEx(ecl, 0xd264, 0xd294, 120);
                ecl << pair { 0xd508, (int16_t)0x0 };

                ecl << pair { 0x0ec0c, 0x0 };
                ecl << pair { 0x0f468, 0x0 };
                ecl << pair { 0x0f650, 0x3d };
                ecl << pair { 0x10188, 0x0 };
                break;
            case 4:
                ECLJumpEx(ecl, 0xd264, 0xd294, 120);
                ecl << pair { 0xd508, (int16_t)0x0 };
                ecl << pair { 0xD620, (int16_t)0x0 };

                ecl << pair { 0x0ec0c, 0x0 };
                ecl << pair { 0x0f468, 0x0 };
                ecl << pair { 0x0f650, 0x3d };
                ecl << pair { 0x0fa90, 0x0 };
                ecl << pair { 0x10188, 0x0 };
                break;
            case 5:
                ECLJumpEx(ecl, 0xd264, 0xd294, 120);
                ecl << pair{0xd508, (int16_t)0x0};

                ecl << pair{0x0ec0c, 0x0};
                ecl << pair{0x0f468, 0x0};
                ecl << pair{0x0f650, 0x3d};
                ecl << pair{0x0fa90, 0x0};
                ecl << pair{0x0ffdc, 99999999};
                ecl << pair{0x10188, 0x0};
                break;
            case 6:
                ECLJumpEx(ecl, 0xd264, 0xd294, 120);
                ecl << pair { 0xd508, (int16_t)0x0 };

                ecl << pair { 0x0ec0c, 0x0 };
                ecl << pair { 0x0f468, 0x0 };
                ecl << pair { 0x0f650, 0x3d };
                ecl << pair { 0x0fa90, 0x0 };
                ecl << pair { 0x0ffdc, 0x0 };
                ecl << pair { 0x10188, 0x0 };
                break;
            }
            break;
        case THPrac::TH12::TH12_ST6_BOSS9:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x35};
            ECLJumpEx(ecl, 0x9030, 0x9508, 0);
            ecl << pair{0x8f44, (int16_t)0x0};
            ecl << pair{0x8fdc, 10};
            break;
        case THPrac::TH12::TH12_ST6_BOSS10:
            ECLJumpEx(ecl, 0x1a3c0, 0x1a508, 59);
            ecl << pair{0x0a44, (int8_t)0x36};
            ECLJumpEx(ecl, 0x98f8, 0x99ac, 0);
            ecl << pair{0x9834, (int16_t)0x0};
            ecl << pair{0x9894, 10};

            if (thPracParam.phase == 1) {
                ecl << pair{0x12a28, 0x118c};
            }
            break;
        case THPrac::TH12::TH12_ST7_MID1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0xdb14, 0xdc28, 59);
            else
                ECLJumpEx(ecl, 0xdb14, 0xdc3c, 59);
            break;
        case THPrac::TH12::TH12_ST7_MID2:
            ECLJumpEx(ecl, 0xdb14, 0xdc3c, 59);
            ecl << pair{0x4099, (int8_t)0x32};
            ECLJumpEx(ecl, 0x52a0, 0x530c, 0);
            ECLJumpEx(ecl, 0x5374, 0x53b4, 0);
            ecl << pair{0x5194, (int16_t)0x0} << pair{0x5350, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST7_MID3:
            ECLJumpEx(ecl, 0xdb14, 0xdc3c, 59);
            ecl << pair{0x4099, (int8_t)0x33};
            ECLJumpEx(ecl, 0x5fd4, 0x6040, 0);
            ECLJumpEx(ecl, 0x60a8, 0x60e8, 0);
            ecl << pair{0x5ec8, (int16_t)0x0} << pair{0x6084, (int16_t)0x0};
            break;
        case THPrac::TH12::TH12_ST7_END_NS1:
            if (thPracParam.dlg)
                ECLJumpEx(ecl, 0xdb14, 0xdd5c, 71);
            else
                nue();
            break;
        case THPrac::TH12::TH12_ST7_END_S1:
            nue();
            ecl << pair{0x788, 0x8fc};
            ecl << pair{0xab0, 9999};
            break;
        case THPrac::TH12::TH12_ST7_END_NS2:
            nue();
            ecl << pair{0x98c, (int8_t)0x32};
            ECLJumpEx(ecl, 0x185c, 0x18dc, 0);
            ecl << pair{0x1768, (int16_t)0x0} << pair{0x1920, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S2:
            nue();
            ecl << pair{0x98c, (int8_t)0x32};
            ECLJumpEx(ecl, 0x185c, 0x18dc, 0);
            ecl << pair{0x1768, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x15c4, 0x514};
            break;
        case THPrac::TH12::TH12_ST7_END_NS3:
            nue();
            ecl << pair{0x98c, (int8_t)0x33};
            ECLJumpEx(ecl, 0x2240, 0x22c0, 0);
            ecl << pair{0x2160, (int16_t)0x0} << pair{0x2304, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S3:
            nue();
            ecl << pair{0x98c, (int8_t)0x33};
            ECLJumpEx(ecl, 0x2240, 0x22c0, 0);
            ecl << pair{0x2160, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x1fbc, 0x0a8c};
            break;
        case THPrac::TH12::TH12_ST7_END_NS4:
            nue();
            ecl << pair{0x98c, (int8_t)0x34};
            ECLJumpEx(ecl, 0x2dcc, 0x2e4c, 0);
            ecl << pair{0x2cd8, (int16_t)0x0} << pair{0x2e90, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S4:
            nue();
            ecl << pair{0x98c, (int8_t)0x34};
            ECLJumpEx(ecl, 0x2dcc, 0x2e4c, 0);
            ecl << pair{0x2cd8, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x2b34, 0x6A4};
            break;
        case THPrac::TH12::TH12_ST7_END_NS5:
            nue();
            ecl << pair{0x98c, (int8_t)0x35};
            ECLJumpEx(ecl, 0x3a2c, 0x3aac, 0);
            ecl << pair{0x3938, (int16_t)0x0} << pair{0x3af0, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S5:
            nue();
            ecl << pair{0x98c, (int8_t)0x35};
            ECLJumpEx(ecl, 0x3a2c, 0x3aac, 0);
            ecl << pair{0x3938, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x3794, 0x0e10};
            break;
        case THPrac::TH12::TH12_ST7_END_NS6:
            nue();
            ecl << pair{0x98c, (int8_t)0x36};
            ECLJumpEx(ecl, 0x44cc, 0x454c, 0);
            ecl << pair{0x43d8, (int16_t)0x0} << pair{0x4590, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S6:
            nue();
            ecl << pair{0x98c, (int8_t)0x36};
            ECLJumpEx(ecl, 0x44cc, 0x454c, 0);
            ecl << pair{0x43d8, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x4234, 0x0a8c};
            break;
        case THPrac::TH12::TH12_ST7_END_NS7:
            nue();
            ecl << pair{0x98c, (int8_t)0x37};
            ECLJumpEx(ecl, 0x51e8, 0x5268, 0);
            ecl << pair{0x50f4, (int16_t)0x0} << pair{0x52ac, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S7:
            nue();
            ecl << pair{0x98c, (int8_t)0x37};
            ECLJumpEx(ecl, 0x51e8, 0x5268, 0);
            ecl << pair{0x50f4, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x4f50, 0x898};
            break;
        case THPrac::TH12::TH12_ST7_END_NS8:
            nue();
            ecl << pair{0x98c, (int8_t)0x38};
            ECLJumpEx(ecl, 0x5f04, 0x5f84, 0);
            ecl << pair{0x5e10, (int16_t)0x0} << pair{0x5fa8, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S8:
            nue();
            ecl << pair{0x98c, (int8_t)0x38};
            ECLJumpEx(ecl, 0x5f04, 0x5f84, 0);
            ecl << pair{0x5e10, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            ecl << pair{0x5c6c, 0x898};
            break;
        case THPrac::TH12::TH12_ST7_END_S9:
            nue();
            ecl << pair{0x98c, (int8_t)0x39};
            ECLJumpEx(ecl, 0x71dc, 0x725c, 0);
            ecl << pair{0x7114, (int16_t)0x0} << pair{0x72a0, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};
            break;
        case THPrac::TH12::TH12_ST7_END_S10:
            nue();
            ecl << pair{0x98c, (int8_t)0x31} << pair{0x98d, (int8_t)0x30};
            ECLJumpEx(ecl, 0xfc0, 0x106c, 0);
            ecl << pair{0xe6c, (int16_t)0x0} << pair{0xed8, (int16_t)0x0} << pair{0xeec, (int16_t)0x0};
            ecl << pair{0x7bc, 0} << pair{0x7c0, 0x43000000};

            switch (thPracParam.phase) {
                case 1:
                    ecl << pair{0x7a74, 180};
                    ECLSetHealth(ecl, 0x7b00, 0, 4600);
                    ECLJumpEx(ecl, 0x7b14, 0x7e8c, 0);
                    break;
                case 2:
                    ecl << pair{0x7a74, 180};
                    ECLSetHealth(ecl, 0x7b00, 0, 3000);
                    ECLJumpEx(ecl, 0x7b14, 0x823c, 0);
                    break;
                case 3:
                    ecl << pair{0x7a74, 180};
                    ECLSetHealth(ecl, 0x7b00, 0, 1150);
                    ECLJumpEx(ecl, 0x7b14, 0x8610, 0);
                    break;
                case 4:
                    ecl << pair(0x7b48, 0x0e1c); // EXTRA
                    ecl << pair(0x8958, (int16_t)0x15); // EXTRA
                    ecl << pair(0x895e, (int16_t)0x0ff); // EXTRA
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
        ecl.SetBaseAddr((void*)GetMemAddr(0x4b43dc, 0x64, 0xC));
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
    __declspec(noinline) void TH12AddVentra(int ventra)
    {
        int32_t item_struct = GetMemAddr(0x4b44f0, 0x171254);
        ventra -= 1;
#ifndef __clang__
        __asm mov eax, ventra;
        __asm mov ecx, item_struct;
        __asm mov edx, 0x4270b0;
        __asm call edx;
#else
        asm volatile(
            "call *%[func]"
            :
            : [func] "r"(0x4270b0), "c"(item_struct), "a"(ventra)
        );
#endif
    }



#endif
    static void RenderLockTimer(ImDrawList* p)
    {
        if (g_lock_timer_flag) {
            g_lock_timer++;
            g_lock_timer_flag = false;
        }

        if (g_adv_igi_options.enable_lock_timer_autoly && *THOverlay::singleton().mTimeLock) {
            std::string time_text = std::format("{:.2f}", (float)g_lock_timer / 60.0f);
            auto sz = ImGui::CalcTextSize(time_text.c_str());
            p->AddRectFilled({ 32.0f, 0.0f }, { 110.0f, sz.y }, 0xFFFFFFFF);
            p->AddText({ 110.0f - sz.x, 0.0f }, 0xFF000000, time_text.c_str());
        }
    }

#ifndef THPRAC_PORTABLE
    HOOKSET_DEFINE(THMainHook)
    EHOOK_DY(th12_inf_lives, 0x4381E7,6,{
        if ((*(THOverlay::singleton().mInfLives))) {
            if (!g_adv_igi_options.map_inf_life_to_no_continue) {
                *(DWORD*)(0x004B0C98) = *(DWORD*)(0x004B0C98)+1;
            } else {
                if (*(DWORD*)(0x004B0C98) == 0)
                    *(DWORD*)(0x004B0C98) = 1;
            }
        }
    })
    EHOOK_DY(th12_everlasting_bgm, 0x454960, 10, {
        int32_t retn_addr = ((int32_t*)pCtx->Esp)[0];
        int32_t bgm_cmd = ((int32_t*)pCtx->Esp)[1];
        int32_t bgm_id = ((int32_t*)pCtx->Esp)[2];
        // 4th stack item = i32 call_addr

        bool el_switch;
        bool is_practice;
        bool result;

        el_switch = *(THOverlay::singleton().mElBgm) && !THGuiRep::singleton().mRepStatus && thPracParam.mode && thPracParam.section;
        is_practice = (*((int32_t*)MODEFLAGS) & 0x1);
        result = ElBgmTest<0x430183, 0x4226c7, 0x432820, 0x432982, 0xffffffff>(
            el_switch, is_practice, retn_addr, bgm_cmd, bgm_id, 0xffffffff);

        if (result) {
            pCtx->Eip = 0x4549f4;
        }
    })
    EHOOK_DY(th12_param_reset, 0x43fdfb, 7, {
        thPracParam.Reset();
    })
    EHOOK_DY(th12_prac_menu_1, 0x446059, 7, {
        THGuiPrac::singleton().State(1);
    })
    EHOOK_DY(th12_prac_menu_2, 0x44607b, 3, {
        THGuiPrac::singleton().State(2);
    })
    EHOOK_DY(th12_prac_menu_3, 0x4462d3, 7, {
        THGuiPrac::singleton().State(3);
    })
    EHOOK_DY(th12_prac_menu_4, 0x44636b, 7, {
        THGuiPrac::singleton().State(4);
    })
    PATCH_DY(th12_prac_menu_enter_1, 0x446138, "eb")
    EHOOK_DY(th12_prac_menu_enter_2, 0x446333, 1, {
        pCtx->Eax = thPracParam.stage;
    })
    EHOOK_DY(th12_disable_prac_menu_1, 0x4464e5, 2, {
        pCtx->Eip = 0x44651a;
    })
    PATCH_DY(th12_disable_prac_menu_2, 0x44603e, "83c4106690")
    EHOOK_DY(th12_patch_main, 0x40e8df, 1, {
        uint32_t stageNum = GetMemContent(STAGE_NUM);

        if (stageNum == 1 && !THGuiRep::singleton().mRepStatus && !thPracParam.mode)
            thPracParam.Reset();
        else if (stageNum > 1 && stageNum <= 6 && !(GetMemContent(MODEFLAGS) & 0b10000)) {

            if (THGuiRep::singleton().mRepStatus) { // Playback
                for (int i = 0; i < playerDmgSrcCnt; i++) // if there are already active sources, its a transition - skip
                    if (player->damage_sources[i].flags & 1)
                        return;

                const auto& stageSrcs = thPracParam.reimuADmgSrcs[stageNum - 2];

                if (stageSrcs.size() > 0) {
                    uint32_t curSrcIndex = 0;

                    for (size_t i = 0; i < stageSrcs.size() && i < playerDmgSrcCnt; i++)
                        player->damage_sources[curSrcIndex++] = stageSrcs[i];
                }
            } else { // Recording
                for (int i = 0; i < playerDmgSrcCnt; i++)
                    if (player->damage_sources[i].flags & 1) // (erroneously) active damage source
                        thPracParam.reimuADmgSrcs[stageNum - 2].push_back(player->damage_sources[i]);
            }
        }
        if (thPracParam.mode == 1) {
            *(int32_t*)(0x4b0c44) = (int32_t)(thPracParam.score / 10);
            *(int32_t*)(0x4b0c98) = thPracParam.life;
            *(int32_t*)(0x4b0c9c) = thPracParam.life_fragment ? (thPracParam.life_fragment + 1) : 0;
            *(int32_t*)(0x4b0ca0) = thPracParam.bomb;
            *(int32_t*)(0x4b0ca4) = thPracParam.bomb_fragment * 2;
            *(int32_t*)(0x4b0c48) = thPracParam.power;
            *(int32_t*)(0x4b0c78) = thPracParam.value * 100;
            *(int32_t*)(0x4b0cdc) = thPracParam.graze;
            *(int32_t*)(*(uint32_t*)0x4b44f0 + 0x666fe0) = thPracParam.ufo_side;

            if (thPracParam.ventra_1) {
                TH12AddVentra(thPracParam.ventra_1);
                if (thPracParam.ventra_2) {
                    TH12AddVentra(thPracParam.ventra_2);
                    if (thPracParam.ventra_3) {
                        TH12AddVentra(thPracParam.ventra_3);
                    }
                }
            }

            THSectionPatch();
        }
        thPracParam._playLock = true;

        // fix potential desync w/ iframes being given to player
        // when starting replay on non-st1
        if (!THGuiRep::singleton().mRepStatus)
            return; // must be in replay
        if ((GetMemContent(STAGE_NUM) - 1) % 6 == 0)
            return; // must not be st1/7
        if (!GetMemContent(REPLAY_MGR_PTR, 0xa8 + 0x24 * 1))
            return; // must have st1 in replay

        player->iframes.previous = 1;
        player->iframes.current = 0;
        player->iframes.current_f = 0.0f;
    })
    EHOOK_DY(th12_bgm, 0x42293a, 1, {
        if (THBGMTest()) {
            PushHelper32(pCtx, 1);
            pCtx->Eip = 0x42293b;
        }
    })
    EHOOK_DY(th12_rep_save, 0x43c32c, 7, {
        char* repName = (char*)(pCtx->Esp + 0x28);
        if (thPracParam.mode || !(GetMemContent(CHARA) || GetMemContent(SUBSHOT)))
            THSaveReplay(repName); // thprac mode or ReimuA
    })
    EHOOK_DY(th12_rep_menu_1, 0x4467df, 3, {
        THGuiRep::singleton().State(1);
    })
    EHOOK_DY(th12_rep_menu_2, 0x4468f8, 5, {
        THGuiRep::singleton().State(2);
    })
    EHOOK_DY(th12_rep_menu_3, 0x446ab1, 2, {
        THGuiRep::singleton().State(3);
    })
    EHOOK_DY(th12_update, 0x4625fb, 1, {
        GameGuiBegin(IMPL_WIN32_DX9, !THAdvOptWnd::singleton().IsOpen());

        // Gui components update
        THGuiPrac::singleton().Update();
        THGuiRep::singleton().Update();
        THOverlay::singleton().Update();
        TH12InGameInfo::singleton().Update();
        
        auto p = ImGui::GetOverlayDrawList();
        // in case boss movedown do not disabled when playing normal games
        {
            if (THAdvOptWnd::singleton().forceBossMoveDown) {
                auto sz = ImGui::CalcTextSize(S(TH_BOSS_FORCE_MOVE_DOWN));
                p->AddRectFilled({ 120.0f, 0.0f }, { sz.x + 120.0f, sz.y }, 0xFFCCCCCC);
                p->AddText({ 120.0f, 0.0f }, 0xFFFF0000, S(TH_BOSS_FORCE_MOVE_DOWN));
            }
        }
        SSS::SSS_Update(12);
        
        if (g_adv_igi_options.show_keyboard_monitor && player) {
            g_adv_igi_options.keyboard_style.size = { 40.0f, 40.0f };
            KeysHUD(12, { 1280.0f, 0.0f }, { 835.0f, 0.0f }, g_adv_igi_options.keyboard_style);
        }


        {
            //0x4B0CE0 prac mode
            if (g_show_bullet_hitbox) 
            {
                bool is_prac = ((*(byte*)(0x4B0CE0) == 0x10));
                bool is_rep = false;
                if (*(DWORD*)(0x4B4518))
                {
                    is_rep = (*(DWORD*)(*(DWORD*)(0x4B4518) + 0x10) == 1);
                }
                if (is_prac || is_rep)
                {
                    ImGuiIO& io = ImGui::GetIO();
                    float x_ratio = io.DisplaySize.x / 1280.0f;
                    float y_ratio = io.DisplaySize.y / 960.0f;
                    p->PushClipRect({ 64.0f * x_ratio, 32.0f * y_ratio }, { 832.0f * x_ratio, 928.0f * y_ratio });
                    for (auto& i : g_th12_laser_hit_draw_vec) {
                        p->AddQuadFilled(i.posA, i.posB, i.posC, i.posD, 0x88CC0000);
                        p->AddQuad(i.posA, i.posB, i.posC, i.posD, 0xCCFFFFFF);
                    }
                    g_th12_laser_hit_draw_vec = {};
                    p->PopClipRect();
                }
            }
        }
        RenderLockTimer(p);
        GameUpdateOuter(p, 12);

        bool drawCursor = THAdvOptWnd::StaticUpdate() || THGuiPrac::singleton().IsOpen();
        GameGuiEnd(drawCursor);
    })
    EHOOK_DY(th12_player_state, 0x436BA0,1,{
        if (g_adv_igi_options.show_keyboard_monitor)
            RecordKey(12, *(DWORD*)(0x4D49D0));
    })
    EHOOK_DY(th12_render, 0x462722, 1, {
        GameGuiRender(IMPL_WIN32_DX9);
    })
    HOOKSET_ENDDEF()

    HOOKSET_DEFINE(THInGameInfo)
    EHOOK_DY(th12_game_start, 0x421DEF,6,// gamestart-bomb set
    {
        TH12InGameInfo::singleton().mBombCount = 0;
        TH12InGameInfo::singleton().mMissCount = 0;
        TH12InGameInfo::singleton().mRUFOCount = 0;
        TH12InGameInfo::singleton().mGUFOCount = 0;
        TH12InGameInfo::singleton().mBUFOCount = 0;
        TH12InGameInfo::singleton().mCUFOCount = 0;

        TH12InGameInfo::singleton().mRVentraCount_Get = 0;
        TH12InGameInfo::singleton().mBVentraCount_Get = 0;
        TH12InGameInfo::singleton().mGVentraCount_Get = 0;

        TH12InGameInfo::singleton().mRVentraCount_Drop = 0;
        TH12InGameInfo::singleton().mBVentraCount_Drop = 0;
        TH12InGameInfo::singleton().mGVentraCount_Drop = 0;
        TH12InGameInfo::singleton().mCVentraCount_Drop = 0;
    })
    EHOOK_DY(th12_bomb_dec, 0x422F28,5, // bomb dec
    {
        TH12InGameInfo::singleton().mBombCount++;
    })
    EHOOK_DY(th12_life_dec, 0x4381E2,5, // life dec
    {
        TH12InGameInfo::singleton().mMissCount++;
        FastRetry(thPracParam.mode);
    })
    EHOOK_DY(th12_ufo_spawn, 0x44A909, 7, // spawn ufo
    {
        int32_t type = pCtx->Eax;
        if (type == 0)
            TH12InGameInfo::singleton().mRUFOCount++;
        else if (type == 1)
            TH12InGameInfo::singleton().mBUFOCount++;
        else if (type == 2)
            TH12InGameInfo::singleton().mGUFOCount++;
        else if (type == 3)
            TH12InGameInfo::singleton().mCUFOCount++;
    })
    EHOOK_DY(th12_ufo_item, 0x4270b0, 3, { // ufo item eat
        int32_t type = pCtx->Eax;
        switch (type)
        {
            case 0:TH12InGameInfo::singleton().mRVentraCount_Get++;break;
            case 1:TH12InGameInfo::singleton().mBVentraCount_Get++;break;
            case 2:TH12InGameInfo::singleton().mGVentraCount_Get++;break;
            default:
                break;
        }
    })
    EHOOK_DY(th12_ufo_item2, 0x427411, 6, { // ufo item drop
        int32_t type = pCtx->Eax;
        switch (type)
        {
            case 0:TH12InGameInfo::singleton().mRVentraCount_Drop++;break;
            case 1:TH12InGameInfo::singleton().mBVentraCount_Drop++;break;
            case 2:TH12InGameInfo::singleton().mGVentraCount_Drop++;break;

            case 3:TH12InGameInfo::singleton().mCVentraCount_Drop++;break;
            case 4:TH12InGameInfo::singleton().mCVentraCount_Drop++;break;
            case 5:TH12InGameInfo::singleton().mCVentraCount_Drop++;break;
            default:
                break;
        }
    })
    EHOOK_DY(th12_lock_timer1, 0x41D4E5, 6, // initialize
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th12_lock_timer2, 0x418975, 5, // EndSpellCard case 423
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th12_lock_timer3, 0x419159, 5, // SetChapter case 424
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th12_lock_timer4, 0x417AEF, 2, // set boss mode case 412
    {
        g_lock_timer = 0;
    })
    EHOOK_DY(th12_lock_timer5, 0x41A821, 6, // decrease time (update)
    {
        g_lock_timer_flag = true;
    })
    HOOKSET_ENDDEF()

    static __declspec(noinline) void THGuiCreate()
    {
        // Init
        if (ImGui::GetCurrentContext()) {
            return;
        }
        GameGuiInit(IMPL_WIN32_DX9, 0x4ce8f0, 0x4cf3f0,
            Gui::INGAGME_INPUT_GEN2, 0x4d48c4, 0x4d48c0, 0,
            -1);
        SetDpadHook(0x462CAF, 2);

        // Gui components creation
        THGuiPrac::singleton();
        THGuiRep::singleton();
        THOverlay::singleton();
        TH12InGameInfo::singleton();

        // Hooks
        EnableAllHooks(THMainHook);
        EnableAllHooks(THInGameInfo);

        // Reset thPracParam
        thPracParam.Reset();
    }
    HOOKSET_DEFINE(THInitHook)
    PATCH_DY(th12_disable_demo, 0x43f78f, "ffffff7f")
    PATCH_DY(th12_disable_mutex, 0x44f603, "eb")
    PATCH_DY(th12_startup_1, 0x43f357, "eb")
    PATCH_DY(th12_startup_2, 0x43fe69, "eb")
    EHOOK_DY(th12_gui_init_1, 0x440808, 3, {
        self->Disable();
        THGuiCreate();
    })
    EHOOK_DY(th12_gui_init_2, 0x4511f9, 1, {
        self->Disable();
        THGuiCreate();
    })
    HOOKSET_ENDDEF()
}

void TH12Init()
{
    EnableAllHooks(TH12::THInitHook);
    InitHook(12,(void*)0x450dcc);
    if (GetModuleHandleA("vpatch_th12.dll")) {
        InitHook(12,(void*)((DWORD)GetModuleHandleA("vpatch_th12.dll") + 0x54ce));
    }
}
#else

    // DS12 v1 is the on-disk extension consumed by both Game.cpp and
    // damage-sources.mjs. Only the format boundary knows its word offsets.
    namespace damage {
        using th12::pw::Manager;
        using th12::pw::DamageSource;
        constexpr int Magic = 0x32315344, Version = 1, HeaderWords = 6, SourceWords = 18;
        enum class EntryResult {
            Invalid = -1, NotApplicable, Recorded, Restored, PreservedTransition, Unavailable
        };
        static EntryResult result;
        static bool fullReimuA, replay;
        static int currentStage;
        static uint32_t generation;
        // startGame clears the host pool before the spawn callback. Only a
        // live adjacent transition needs to retain the exact slot positions.
        static std::optional<Manager> transition;
        static std::string failure, stateBuffer;

        static bool applicable() { return Sdl::enabled && fullReimuA; }
        static bool fail(const char* message)
        {
            failure = message;
            return false;
        }

        static void reset()
        {
            ++generation;
            currentStage = 0;
            fullReimuA = replay = false;
            result = EntryResult::NotApplicable;
            transition.reset();
            thPracParam.reimuAPackets = {};
            failure.clear();
            stateBuffer.clear();
        }

        static bool begin(bool isReplay, bool practice, int character, int shot)
        {
            reset();
            if (unsigned(character) > 2 || unsigned(shot) > 1) return fail("Invalid Reimu A identity");
            fullReimuA = !practice && character == 0 && shot == 0;
            replay = isReplay;
            return true;
        }

        static bool armTransition(int from, int to)
        {
            transition.reset();
            if (!applicable()) return true;
            if (from != currentStage || from < 1 || from > 5 || to != from + 1)
                return fail("Expected adjacent Reimu A stages");
            transition = th12::playerDamageSources;
            return true;
        }

        static bool valid(const DamageSource& src, uint32_t nextId, std::unordered_set<uint32_t>& ids)
        {
            if (!src.id || src.id >= nextId || !ids.insert(src.id).second ||
                !(src.flags & 1u) || (src.flags & ~3u)) return false;
            if (src.damage < 0 || src.accumulated < 0 || src.limit < 0 || src.cadence < 0 ||
                src.damage > std::numeric_limits<int>::max() - src.accumulated) return false;
            for (float field : { src.x, src.y, src.radius, src.growth, src.width, src.height,
                                 src.widthGrowth, src.heightGrowth, src.angle, src.remainingTime })
                if (!std::isfinite(field)) return false;
            // Manager::tick converts remainingTime back to a signed integer.
            return double(src.remainingTime) >= double(std::numeric_limits<int>::min()) + 16384 &&
                   double(src.remainingTime) <= double(std::numeric_limits<int>::max()) - 16384;
        }

        static bool decode(std::span<const int32_t> packet, Manager& pool)
        {
            if (packet.size() < HeaderWords || packet[0] != Magic || packet[1] != Version ||
                packet[2] < 2 || packet[2] > 6 || !packet[3] || packet[4] < 0 ||
                size_t(packet[4]) > pool.sources.size() || packet[5] != SourceWords ||
                packet.size() != size_t(HeaderWords + packet[4] * SourceWords))
                return fail("Invalid DS12 header or length");

            pool.nextId = uint32_t(packet[3]);
            std::unordered_set<uint32_t> ids;
            for (int i = 0; i < packet[4]; ++i) {
                const auto words = packet.subspan(HeaderWords + i * SourceWords, SourceWords);
                auto& src = pool.sources[i];
                src.id = uint32_t(words[0]);
                size_t index = 1;
                for (float* dst : { &src.x, &src.y, &src.radius, &src.growth, &src.width, &src.height,
                                    &src.widthGrowth, &src.heightGrowth, &src.angle })
                    *dst = std::bit_cast<float>(words[index++]);
                src.ticks = words[10];
                src.previousTicks = words[11];
                src.damage = words[12];
                src.accumulated = words[13];
                src.limit = words[14];
                src.cadence = words[15];
                src.flags = uint32_t(words[16]);
                src.remainingTime = std::bit_cast<float>(words[17]);
                if (!valid(src, pool.nextId, ids)) return fail("Invalid or duplicate DS12 source");
            }
            return true;
        }

        static bool load(const int32_t* words, int count)
        {
            failure.clear();
            if (!applicable() || !replay || !words || count < HeaderWords)
                return fail("Expected full Reimu A replay data");
            Manager decoded{};
            if (!decode({words, size_t(count)}, decoded)) return false;
            thPracParam.reimuAPackets[words[2] - 2].assign(words, words + count);
            return true;
        }

        static bool record(int stage, const Manager& pool)
        {
            if (!pool.nextId) return fail("Damage source ID overflow");
            std::vector<int32_t> packet{Magic, Version, stage, int32_t(pool.nextId), 0, SourceWords};
            std::unordered_set<uint32_t> ids;
            for (const auto& src : pool.sources) {
                if (!(src.flags & 1u)) continue;
                if (!valid(src, pool.nextId, ids)) return fail("Invalid active damage source");
                ++packet[4];
                packet.push_back(int32_t(src.id));
                for (float value : { src.x, src.y, src.radius, src.growth, src.width, src.height,
                                     src.widthGrowth, src.heightGrowth, src.angle })
                    packet.push_back(std::bit_cast<int32_t>(value));
                packet.insert(packet.end(), { src.ticks, src.previousTicks, src.damage, src.accumulated,
                    src.limit, src.cadence, int32_t(src.flags), std::bit_cast<int32_t>(src.remainingTime) });
            }
            thPracParam.reimuAPackets[stage - 2] = std::move(packet);
            return true;
        }

        static const std::vector<int32_t>& stageWords(int stage)
        {
            static const std::vector<int32_t> empty;
            if (!applicable() || stage < 2 || stage > 6) return empty;
            return thPracParam.reimuAPackets[stage - 2];
        }

        static const std::string& snapshot()
        {
            rapidjson::StringBuffer buffer;
            rapidjson::Writer<rapidjson::StringBuffer> out(buffer);
            out.StartObject();
            out.Key("schema"); out.String("th12-portable-damage-source/1");
            out.Key("applicable"); out.Bool(applicable());
            out.Key("replay"); out.Bool(replay);
            out.Key("stage"); out.Int(currentStage);
            out.Key("generation"); out.Uint(generation);
            out.Key("entryResult"); out.Int(int(result));
            out.Key("recordedStages"); out.StartArray();
            for (int stage = 2; stage <= 6; ++stage)
                if (!stageWords(stage).empty()) out.Int(stage);
            out.EndArray();
            out.Key("nativeBlobImport"); out.Bool(false);
            out.Key("error"); out.String(failure.c_str());
            out.EndObject();
            stateBuffer.assign(buffer.GetString(), buffer.GetSize());
            return stateBuffer;
        }
    }

    using ReplayToolState = std::array<int32_t, 3>;
    static bool live, playback, modified;
    static int32_t resolvedInput[2], lastFiltered;
    static uint32_t generation;
    static std::string failure, stateBuffer;
    static ReplayToolState liveTools;
    static std::vector<std::vector<uint8_t>> pristineFiles;

    static bool fail(const char* message)
    {
        failure = message;
        return false;
    }

    static bool patchProgram()
    {
        using namespace th12;
        const auto& original = pristineFiles.empty() ? program.files : pristineFiles;
        if (original.size() < (stageNumber == 7 ? 3u : 2u)) return fail("Incomplete TH12 ECL set");
        Program next;
        // Resolve the routine table before editing instructions. Jumps may
        // deliberately leave unreachable data between executable bodies.
        for (const auto& bytes : original)
            if (!next.add(bytes.data(), uint32_t(bytes.size()))) return fail("Invalid TH12 ECL table");
        if (thPracParam.mode && thPracParam.section) {
            std::vector<std::span<uint8_t>> files;
            for (auto& file : next.files) files.emplace_back(file);
            files[0] = files[1];
            ECLHelper ecl;
            ecl.SetBaseAddr(files);
            THSectionPatch(ecl);
            if (!ecl.valid) return fail("TH12 patch outside selected stage");
        }
        if (pristineFiles.empty()) pristineFiles = original;
        program = std::move(next);
        return true;
    }

    static bool validParameters(const THPracParam& p, int diff = -1)
    {
        // Match the limits of THGuiPrac even for parameters read from a replay.
        auto within = [](int value, unsigned limit) { return unsigned(value) <= limit; };
        if (!within(p.mode, 1) || !within(p.stage, 6) ||
            p.score < 0 || p.score > 9999999990LL || p.score % 10 ||
            !within(p.life, 9) || !within(p.life_fragment, 3) ||
            !within(p.bomb, 9) || !within(p.bomb_fragment, 2) ||
            !within(p.power, 400) || !within(p.value, 999990) || p.value % 10 ||
            !within(p.graze, 999999) || !within(p.ufo_side, 1))
            return fail("Practice parameters are outside original TH12 bounds");
        bool empty = false;
        for (int slot : {p.ventra_1, p.ventra_2, p.ventra_3}) {
            if (!within(slot, 3)) return fail("Invalid Ventra color");
            if (slot && empty) return fail("Ventra slots must be filled from left to right");
            empty = !slot;
        }

        if (!p.mode) return true;
        if (p.section >= 10000) {
            const auto& counts = THGuiPrac::mChapterSetup[p.stage];
            if (p.section / 100 != p.stage + 101 || ! (p.section % 100) ||
                p.section % 100 > counts[0] + counts[1]) return fail("Invalid chapter");
        } else if (p.section) {
            if (unsigned(p.section) >= std::size(th_sections_bgm)) return fail("Unknown section");
            bool found = false;
            for (auto& group : th_sections_cba[p.stage])
                for (auto id : group) found |= p.section == id;
            if (!found || (diff >= 0 && !th_sections_str[0][std::min(diff, 3)][p.section]))
                return fail("Section is unavailable");
        }
        if (p.dlg && !THGuiPrac::SectionHasDlg(p.section)) return fail("Invalid dialogue");
        auto phases = THGuiPrac::PhaseNames(p.section);
        int n = 0;
        if (phases) while (phases[n]) ++n;
        return unsigned(p.phase) < unsigned(std::max(n, 1)) || fail("Invalid phase");
    }

    static bool configure(const int32_t* w, int count)
    {
        failure.clear();
        if (!Sdl::enabled) return fail("THPrac disabled");
        // bridge.mjs::parameterWords v1. Both the original 20-word packet
        // and its spell-angle extension populate the single purple preset.
        if (!w || (count != 20 && count != 25) || w[0] != 1 ||
            unsigned(w[5]) > 1 || unsigned(w[19]) > 1 || w[7] < 0)
            return fail("Invalid TH12 practice ABI version or word count");
        THPracParam p{};
        p.mode = w[1];
        p.stage = w[2];
        p.section = w[3];
        p.phase = w[4];
        p.dlg = w[5] != 0;
        p.score = (int64_t(w[7]) << 32) | uint32_t(w[6]);
        int index = 8;
        for (auto* value : { &p.life, &p.life_fragment, &p.bomb, &p.bomb_fragment, &p.power,
                             &p.value, &p.graze, &p.ufo_side, &p.ventra_1, &p.ventra_2, &p.ventra_3 })
            *value = w[index++];
        if (!validParameters(p)) return false;
        if (count == 25) {
            p.sp_phase = w[20];
            if (unsigned(p.sp_phase) > 3) return fail("Invalid phase flags");
            float* angles[] = {&p.phase1, &p.phase2, &p.phase3, &p.phase4};
            for (int i = 0; i < 4; ++i) {
                *angles[i] = std::bit_cast<float>(w[21+i]);
                if (!(std::abs(*angles[i]) <= 3.1415927f)) return fail("Invalid angle");
            }
        }
        if (!p.mode) p.reimuAPackets = std::move(thPracParam.reimuAPackets);
        thPracParam = std::move(p);
        live = modified = false;
        ++generation;
        return true;
    }

    static bool prepare(int difficulty)
    {
        failure.clear();
        if (!Sdl::enabled || unsigned(difficulty)>4 || thPracParam.stage + 1 != th12::stageNumber ||
            (difficulty == 4) != (th12::stageNumber == 7)) return fail("Invalid stage selection");
        if (!validParameters(thPracParam, difficulty) || !patchProgram()) return false;
        live = true;
        return true;
    }

    static int start(int c, int s, int d, int seed)
    {
        using namespace th12;
        if (unsigned(c)>2 || unsigned(s)>1 || unsigned(seed)>65535 || !prepare(d)) return 0;
        return startFullGame(c, s, d, seed, true);
    }

#ifdef TH12_SDL_HOST
    MOD_HOOK(th12host::TitleScenes::tick, MODIFY_CONSTANT, 1800, 1)
    int th12_disable_demo(int limit) { return 0x7fffffff; }
#endif

    // th12_patch_main writes these fields before the first ECL instruction.
    // The host also needs them before option layout and the replay header
    // snapshot, so edit its existing carry just before it enters startGame.
    MOD_HOOK(th12::startFullGame, BEFORE_CALL, &th12::startGame)
    void th12_patch_resources(bool practice, th12::SessionCarry& initial)
    {
        if (!practice || !live || thPracParam.mode != 1) return;
        auto& resources = initial.resources;
        resources.scoreStored = int32_t(thPracParam.score / 10);
        resources.lives = thPracParam.life;
        resources.lifeFragments = thPracParam.life_fragment ? thPracParam.life_fragment + 1 : 0;
        resources.bombs = thPracParam.bomb;
        resources.bombFragments = thPracParam.bomb_fragment * 2;
        resources.power = thPracParam.power;
        resources.pointValueStored = thPracParam.value * 100;
        initial.nativeGlobals[3] = initial.graze = thPracParam.graze;
        for (int slot : {thPracParam.ventra_1, thPracParam.ventra_2, thPracParam.ventra_3})
            if (slot) initial.inventory.append(slot);
    }

    static ReplayToolState replayToolState()
    {
        if (!Sdl::enabled) return {0, 0, 0x3f000000};
        auto& m = THOverlay::singleton();
        auto& a = THAdvOptWnd::singleton();
        auto& info = g_adv_igi_options;
        return {
            int(*m.mMuteki) | (*m.mInfLives << 1) | (*m.mInfBombs << 2) |
            (*m.mInfPower << 3) | (*m.mTimeLock << 4) | (*m.mAutoBomb << 5) |
            (*m.mElBgm << 6) | (a.mOptCtx.all_clear_bonus << 7) | (*m.mEnemyMuteki << 8),
            int(info.map_inf_life_to_no_continue) | (a.forceBossMoveDown << 1) |
                (info.th12_chromatic_ufo << 2), std::bit_cast<int32_t>(g_bossMoveDownRange)
        };
    }

    static void restoreTools(ReplayToolState state)
    {
        if (!Sdl::enabled) return;
        auto& m = THOverlay::singleton();
        auto& a = THAdvOptWnd::singleton();
        const auto mask = state[0];
        m.mMuteki.Toggle(mask & 1);
        m.mInfLives.Toggle(mask & 2);
        m.mInfBombs.Toggle(mask & 4);
        m.mInfPower.Toggle(mask & 8);
        m.mTimeLock.Toggle(mask & 16);
        m.mAutoBomb.Toggle(mask & 32);
        m.mElBgm.Toggle(mask & 64);
        a.mOptCtx.all_clear_bonus = mask & 128;
        m.mEnemyMuteki.Toggle(mask & 256);
        g_adv_igi_options.map_inf_life_to_no_continue = state[1] & 1;
        a.forceBossMoveDown = state[1] & 2;
        g_adv_igi_options.th12_chromatic_ufo = state[1] & 4;
        const auto range = std::bit_cast<float>(state[2]);
        if (range >= 0 && range <= 1) g_bossMoveDownRange = range;
    }

    static void setReplay(bool on)
    {
        if (on == playback) return;
        if (on) {
            liveTools = replayToolState();
            restoreTools({0, 0, 0x3f000000});
        } else restoreTools(liveTools);
        playback = on;
    }

    static void resetTracker()
    {
        auto& i = TH12InGameInfo::singleton();
        i.mMissCount = i.mBombCount = 0;
        i.mRUFOCount = i.mGUFOCount = i.mBUFOCount = i.mCUFOCount = 0;
        i.mRVentraCount_Get = i.mGVentraCount_Get = i.mBVentraCount_Get = 0;
        i.mRVentraCount_Drop = i.mGVentraCount_Drop = i.mBVentraCount_Drop = i.mCVentraCount_Drop = 0;
    }

    static void stageSelected()
    {
        live = false;
        failure.clear();
        pristineFiles.clear();
        g_lock_timer = 0;
        g_lock_timer_flag = false;
        ++generation;
    }

    static bool assisted() { return modified || (Sdl::enabled && live && thPracParam.mode); }

    static const std::string& snapshot()
    {
        auto& config = thPracParam;
        const bool profileEnabled = Sdl::enabled;
        auto toolFlags = replayToolState()[0];
        auto& speed = THAdvOptWnd::singleton().mOptCtx;
        auto& tracker = TH12InGameInfo::singleton();
        const int collected[]{tracker.mRVentraCount_Get, tracker.mGVentraCount_Get, tracker.mBVentraCount_Get};
        const int dropped[]{tracker.mRVentraCount_Drop, tracker.mGVentraCount_Drop, tracker.mBVentraCount_Drop, tracker.mCVentraCount_Drop};
        const int summoned[]{tracker.mRUFOCount, tracker.mGUFOCount, tracker.mBUFOCount, tracker.mCUFOCount};
        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> out(buffer);
        auto flag = [&](const char* key, bool value) { out.Key(key); out.Bool(value); };
        auto number = [&](const char* key, int64_t value) { out.Key(key); out.Int64(value); };
        auto counts = [&](const char* key, const auto& values) {
            out.Key(key);
            out.StartArray();
            for (auto value : values) out.Int(value);
            out.EndArray();
        };
        out.StartObject();
        flag("enabled", profileEnabled);
        flag("active", live);
        flag("replay", playback);
        flag("assisted", assisted());
        number("generation", generation);
        number("tools", toolFlags);
        out.Key("params");
        out.StartObject();
        number("mode", config.mode);
        number("stage", config.stage);
        number("section", config.section);
        number("phase", config.phase);
        flag("dlg", config.dlg);
        number("score", config.score);
        number("life", config.life);
        number("life_fragment", config.life_fragment);
        number("bomb", config.bomb);
        number("bomb_fragment", config.bomb_fragment);
        number("power", config.power);
        number("value", config.value);
        number("graze", config.graze);
        number("ufo_side", config.ufo_side);
        number("ventra_1", config.ventra_1);
        number("ventra_2", config.ventra_2);
        number("ventra_3", config.ventra_3);
        out.EndObject();
        out.Key("speed");
        out.StartObject();
        number("fps", speed.fps);
        number("slow", speed.fps_replay_slow);
        number("fast", speed.fps_replay_fast);
        flag("debug", speed.fps_debug_acc);
        out.EndObject();
        out.Key("tracker");
        out.StartObject();
        number("misses", tracker.mMissCount);
        number("bombs", tracker.mBombCount);
        counts("collected", collected);
        counts("dropped", dropped);
        counts("summoned", summoned);
        out.EndObject();
        out.Key("error");
        out.String(failure.c_str());
        out.EndObject();
        stateBuffer.assign(buffer.GetString(), buffer.GetSize());
        return stateBuffer;
    }

    MOD_HOOK(th12::selectStage, HEAD)
    void th12_select() { stageSelected(); }

    MOD_HOOK(th12::startGame, BEFORE_CALL, &th12::spawn)
    void th12_patch_main(int c, int s, int d, int seed, const int* replayInitial, const th12::SessionCarry* carry)
    {
        if (!carry || live || th12::stageNumber == 1 || th12::stageNumber == 7) resetTracker();
        if (live && thPracParam.mode) {
            if (!replayInitial) th12::spellState.replayWallClock = playback;
            th12::bossMusic = THBGMTest();
            th12::itemManager.tokenSideCounter = thPracParam.ufo_side;
        }
        lastFiltered = 0;
        const int stage = th12::stageNumber;
        if (stage == 1 && !damage::replay && !playback && !thPracParam.mode)
            thPracParam.Reset();

        using damage::EntryResult;
        damage::failure.clear();
        damage::result = EntryResult::NotApplicable;
        if (!damage::applicable()) return;
        auto& pool = th12::playerDamageSources;
        auto active = [&] {
            return std::any_of(pool.sources.begin(), pool.sources.end(),
                               [](const auto& src) { return (src.flags & 1u) != 0; });
        };
        if (damage::transition && stage == damage::currentStage + 1 && !active())
            pool = *damage::transition;
        damage::transition.reset();
        damage::currentStage = stage;
        if (stage < 2 || stage > 6) return;

        // Original th12_patch_main: a running transition takes precedence
        // over the recorded snapshot. Only isolated playback restores slots.
        if (damage::replay) {
            if (active()) {
                damage::result = EntryResult::PreservedTransition;
                return;
            }
            const auto& packet = damage::stageWords(stage);
            if (packet.empty()) {
                damage::fail("Replay has no DS12 data for this stage");
                damage::result = EntryResult::Unavailable;
                return;
            }
            th12::pw::Manager restored{};
            if (!damage::decode(packet, restored)) {
                damage::result = EntryResult::Invalid;
                return;
            }
            pool = restored;
            damage::result = EntryResult::Restored;
        } else {
            damage::result = damage::record(stage, pool) ? EntryResult::Recorded : EntryResult::Invalid;
        }
    }

    MOD_HOOK(th12::startNextStage, CANCEL_WITH)
    std::optional<int> th12_transition()
    {
        auto& flow = th12::fullGameFlow;
        if (flow.status == th12::FullGameStatus::NextStage && !flow.replay &&
            flow.nextStage == th12::stageNumber && !damage::armTransition(flow.stage, th12::stageNumber))
            return 0;
        return {};
    }

    MOD_HOOK(th12::tickGameplay, BEFORE_CALL, &th12::tickPlayer)
    void th12_input(int& held, int& pressed)
    {
        if (!playback) {
            bool keys[256]{};
            constexpr int bits[]{1,2,8,16,32,64,128,256,512,0x80000,0x200000};
            constexpr int codes[]{'Z','X',160,38,40,37,39,27,162,13,'R'};
            for (size_t i=0;i<std::size(bits);++i) keys[codes[i]] = held & bits[i];
            GetKeyboardState_Changed(keys);
            for (size_t i=0;i<std::size(bits);++i)
                if (keys[codes[i]]) held |= bits[i]; else held &= ~bits[i];
            if (keys[161]) held |= 8;
            pressed = (pressed & held) | (held & ~lastFiltered);
            lastFiltered = held;
            if (*THOverlay::singleton().mAutoBomb && th12::playerState == 4 &&
                th12::playerStateTicks < 8 && th12::bombs) {
                held |= 2;
                pressed |= 2;
            }
            if ((replayToolState()[0] & 447) || g_input_opt.disable_xkey || g_input_opt.disable_zkey ||
                g_input_opt.disable_shiftkey || g_input_opt.force_shiftkey || g_fast_re_opt.enable_fast_retry)
                modified = true;
        }
        resolvedInput[0] = held;
        resolvedInput[1] = pressed;
        if (g_adv_igi_options.show_keyboard_monitor) RecordKey(12, held);
        g_th12_laser_hit_draw_vec.clear();
    }

    MOD_HOOK(th12::beginPlayerDeath, CANCEL_IF)
    bool th12_muteki() { return *THOverlay::singleton().mMuteki; }

    MOD_HOOK(th12::tickPlayer, GUARD_DECREMENT, &th12::item_system::ResourceState::bombs)
    bool th12_bomb_dec()
    {
        ++TH12InGameInfo::singleton().mBombCount;
        return !*THOverlay::singleton().mInfBombs;
    }

    MOD_HOOK(th12::tickPlayer, GUARD_DECREMENT, &th12::item_system::ResourceState::lives)
    bool th12_life_dec()
    {
        ++TH12InGameInfo::singleton().mMissCount;
        return !*THOverlay::singleton().mInfLives || (g_adv_igi_options.map_inf_life_to_no_continue && th12::lives > 0);
    }

    MOD_HOOK(th12::item_system::deathPowerDrops, GUARD_STORE, &th12::item_system::ResourceState::power)
    bool th12_inf_power() { return !*THOverlay::singleton().mInfPower; }

    MOD_HOOK(th12::finishEnemyUpdate, MODIFY_VARIABLE, "vulnerable", 1)
    bool th12_enemy_muteki(bool vulnerable) { return vulnerable && !*THOverlay::singleton().mEnemyMuteki; }

    MOD_HOOK(th12::finishEnemyUpdate, GUARD_STORE, &th12::Enemy::phaseAge)
    bool th12_lock_timer5()
    {
        g_lock_timer_flag = true;
        return !*THOverlay::singleton().mTimeLock || th12::gameSpeed != 1;
    }

    MOD_HOOK(th12::tickSpell, MODIFY_ARG, &th12::spell_system::State::tick, 5)
    bool th12_spell_bonus(bool lock) { return lock || *THOverlay::singleton().mTimeLock; }

    MOD_HOOK(th12::awardStageClear, REDIRECT_CALL, &th12::fullGamePractice, 1)
    bool th12_all_clear_bonus()
    {
        return !THAdvOptWnd::singleton().mOptCtx.all_clear_bonus && th12::fullGamePractice();
    }

    MOD_HOOK(th12::command, AFTER_STORE, &th12::Enemy::clampHeight)
    void th12_bossmovedown(th12::Enemy& e, th12::Context& c, int op)
    {
        if (!THAdvOptWnd::singleton().forceBossMoveDown) return;
        float y_max = e.clampY + e.clampHeight * 0.5f;
        float y_min2 = y_max - e.clampHeight * (1.0f - g_bossMoveDownRange);
        e.clampY = (y_max + y_min2) * 0.5f;
        e.clampHeight = y_max - y_min2;
        modified = true;
    }

    MOD_HOOK(th12::command, CASE, 412)
    void th12_lock_timer4() { g_lock_timer = 0; }
    MOD_HOOK(th12::command, CASE, 414)
    void th12_lock_timer3() { g_lock_timer = 0; }
    MOD_HOOK(th12::command, AFTER_CALL, &th12::restoreSpellHistory)
    void th12_lock_timer1() { g_lock_timer = 0; }

    MOD_HOOK(th12::command, HEAD)
    void th12_st6sp1_arg(th12::Enemy& e, th12::Context& c, int op)
    {
        if (op == 423) g_lock_timer = 0;
        if (!g_st6sp1_testargs || th12::stageNumber != 6 || th12::program.files.size() < 2) return;
        const auto& file = th12::program.files[1];
        constexpr size_t positions[]{0xA958,0xADE0,0xA018,0xA4D0};
        for (size_t i = 0; i < 4; ++i)
            if (file.size() >= positions[i] + 20 && c.pc == file.data() + positions[i])
                std::memcpy(&g_st6sp1_args[i], c.pc + 16, 4);
    }

    MOD_HOOK(th12::ufo_system::Manager::tick, AFTER_STORE, &th12::ufo_system::TickResult::spawned)
    void th12_ufo_spawn()
    {
        auto& info = TH12InGameInfo::singleton();
        switch (th12::ufoManager.kind) {
        case 1: ++info.mRUFOCount; break;
        case 2: ++info.mBUFOCount; break;
        case 3: ++info.mGUFOCount; break;
        case -1: ++info.mCUFOCount; break;
        }
    }

    MOD_HOOK_SIG(th12::ufo_system::Manager::collectToken,
        th12::ufo_system::RewardPlan (th12::ufo_system::Manager::*)(const th12::ufo_system::TokenPickup&, th12::item_system::ResourceState&), HEAD)
    void th12_ufo_item(th12::ufo_system::Manager& self, const th12::ufo_system::TokenPickup& pickup, th12::item_system::ResourceState& resources)
    {
        auto& info = TH12InGameInfo::singleton();
        switch (pickup.color) {
        case 0: ++info.mRVentraCount_Get; break;
        case 1: ++info.mBVentraCount_Get; break;
        case 2: ++info.mGVentraCount_Get; break;
        }
    }

    MOD_HOOK_SIG(th12::item_system::Manager::spawn,
        th12::item_system::Entity* (th12::item_system::Manager::*)(const th12::item_system::SpawnRequest&),
        AFTER_STORE, &th12::item_system::Entity::multiplier)
    void th12_ufo_item2(th12::item_system::Manager& self, const th12::item_system::SpawnRequest& r)
    {
        auto& info = TH12InGameInfo::singleton();
        switch (r.type) {
        case 10: ++info.mRVentraCount_Drop; break;
        case 11: ++info.mBVentraCount_Drop; break;
        case 12: ++info.mGVentraCount_Drop; break;
        case 13: case 14: case 15: ++info.mCVentraCount_Drop; break;
        }
    }

    MOD_HOOK(th12::checkLaserLine, HEAD)
    void th12_laser_hit_test(const th12::laser::Vec3& p, float angle, float halfWidth, float length)
    {
        if (!g_show_bullet_hitbox || (!th12::fullGamePractice() && !playback)) return;
        const float a = angle, w = halfWidth;
        const auto point = [&](float along, float side) {
            return ImVec2{(p.x + 224 + along*std::cos(a) - side*std::sin(a))*2,
                          (p.y + 16 + along*std::sin(a) + side*std::cos(a))*2};
        };
        g_th12_laser_hit_draw_vec.push_back({point(0,-w), point(0,w), point(length,w), point(length,-w)});
    }

    extern "C" {
    const int32_t* th12_practice_input() { return resolvedInput; }
    void th12_practice_reset(int clear)
    {
        setReplay(false);
        thPracParam.Reset();
        modified = false;
        stageSelected();
        damage::reset();
        lastFiltered = 0;
        if (!Sdl::enabled) return;
        resetTracker();
        if (clear) {
            restoreTools({0,1,0x3f000000});
            THAdvOptWnd::singleton().mOptCtx = {};
            THAdvOptWnd::singleton().FpsInit();
            THOverlay::singleton().mInGameInfo.Toggle(false);
            THOverlay::singleton().Close();
            THAdvOptWnd::singleton().Close();
            THGuiPrac::singleton().Close();
            g_input_opt = {};
            g_fast_re_opt = {};
        }
    }
    void th12_practice_enabled(int on)
    {
        if (!on && Sdl::enabled) th12_practice_reset(1);
        Sdl::enabled = on != 0;
    }
    int th12_practice_configure(const int32_t* words, int count)
    {
        if (!configure(words, count)) return 0;
        setReplay(words[19]);
        return 1;
    }
    int th12_practice_start(int c,int s,int d,int seed) { return start(c,s,d,seed); }
    int th12_practice_prepare_replay(int d)
    {
        if (!prepare(d)) return 0;
        setReplay(true);
        return 1;
    }
    void th12_practice_replay(int on) { setReplay(on); }
    void th12_practice_tools(int flags)
    {
        if (!Sdl::enabled || playback) return;
        auto state = replayToolState();
        state[0] = flags & 511;
        if (flags & 447) modified = true;
        restoreTools(state);
    }
    void th12_practice_speed(int fps,int slow,int fast,int debug)
    {
        if (!Sdl::enabled) return;
        auto& speed = THAdvOptWnd::singleton().mOptCtx;
        speed.fps = std::clamp(fps,60,6000);
        speed.fps_replay_slow = std::clamp(slow,1,60);
        speed.fps_replay_fast = std::clamp(fast/60,1,21)*60;
        speed.fps_debug_acc = !!debug;
    }
    int th12_practice_custom_speed()
    {
        if (!Sdl::enabled) return 0;
        auto& speed = THAdvOptWnd::singleton().mOptCtx;
        return speed.fps != 60 || speed.fps_replay_slow != 15 ||
               speed.fps_replay_fast != 60 || speed.fps_debug_acc;
    }
    double th12_practice_interval(int replay,int fast,int slow,int debug)
    {
        if (!Sdl::enabled) return 1./60;
        auto& speed = THAdvOptWnd::singleton().mOptCtx;
        if (debug && speed.fps_debug_acc) return 1./9999;
        if (replay && fast) return 1./(speed.fps_replay_fast > 1200 ? 9999 : speed.fps_replay_fast);
        if (replay && slow) return 1./speed.fps_replay_slow;
        return 1./speed.fps;
    }
    const char* th12_practice_state() { return snapshot().c_str(); }
    int th12_practice_state_size() { return int(stateBuffer.size()); }
    int th12_practice_boss_music() { return live && THBGMTest(); }
    int th12_practice_everlasting_bgm()
    {
        return Sdl::enabled && live && thPracParam.mode && thPracParam.section && *THOverlay::singleton().mElBgm;
    }
    int th12_practice_assisted() { return assisted(); }
    const char* th12_practice_error(int ds) { return ds ? damage::failure.c_str() : failure.c_str(); }
    void th12_practice_restore_tools(const int32_t* words)
    {
        if (playback && words) {
            restoreTools({words[0], words[1], words[2]});
        }
    }
    void th12_practice_record_tools(int32_t* words)
    {
        auto values = replayToolState();
        std::copy(values.begin(), values.end(), words);
    }
    int th12_practice_damage_begin(int replay,int practice,int c,int shot) { return damage::begin(replay!=0,practice!=0,c,shot)?1:0; }
    void th12_practice_damage_reset() { damage::reset(); }
    int th12_practice_damage_transition(int from,int to) { return damage::armTransition(from,to)?1:0; }
    int th12_practice_damage_load(const int32_t* words,int count) { return damage::load(words,count)?1:0; }
    const int32_t* th12_practice_damage_stage(int stage) { return damage::stageWords(stage).data(); }
    int th12_practice_damage_stage_words(int stage) { return int(damage::stageWords(stage).size()); }
    const char* th12_practice_damage_state() { return damage::snapshot().c_str(); }
    int th12_practice_damage_state_size() { return int(damage::stateBuffer.size()); }

    int th12_practice_ui_behavior()
    {
        return Sdl::enabled ? int(g_adv_igi_options.disable_master_autoly) |
            (g_fast_re_opt.enable_fast_retry << 1) : 0;
    }
    }

    bool THGuiCreate(int language)
    {
        if (!g_gameGuiContext) {
            InitHook(12);
            if (!GameGuiInit(Gui::INGAGME_INPUT_GEN2, reinterpret_cast<intptr_t>(&pressedKeys),
                             reinterpret_cast<intptr_t>(&repeatedKeys))) {
                ImGui::DestroyContext(g_gameGuiContext);
                g_gameGuiContext = nullptr;
                return false;
            }
        }
        Gui::LocaleSet(static_cast<Gui::locale_t>(language));
        Gui::MenuChordInitArrays();
        THGuiPrac::singleton();
        THGuiRep::singleton();
        THOverlay::singleton();
        TH12InGameInfo::singleton();
        THAdvOptWnd::singleton();
        return true;
    }

    int THGuiWindows()
    {
        return int(THOverlay::singleton().IsOpen()) | (THAdvOptWnd::singleton().IsOpen() << 1)
            | (*THOverlay::singleton().mInGameInfo << 2);
    }

    void THGuiRead(int32_t* words)
    {
        const auto& p = thPracParam;
        const int32_t data[]{1,p.mode,p.stage,p.section,p.phase,int(p.dlg),int32_t(uint64_t(p.score)),
            int32_t(uint64_t(p.score)>>32),p.life,p.life_fragment,p.bomb,p.bomb_fragment,p.power,p.value,
            p.graze,p.ufo_side,p.ventra_1,p.ventra_2,p.ventra_3,0,p.sp_phase,std::bit_cast<int32_t>(p.phase1),
            std::bit_cast<int32_t>(p.phase2),std::bit_cast<int32_t>(p.phase3),std::bit_cast<int32_t>(p.phase4)};
        std::copy(std::begin(data),std::end(data),words);
    }

    void THGuiRestore(int32_t* words, int count)
    {
        if (!words || (count != 20 && count != 25)) return;
        constexpr int limits[]{9,3,9,2,400,999990,999999,1,3,3,3};
        for (int i=0;i<int(std::size(limits));++i) words[i+8]=std::clamp(words[i+8],0,limits[i]);
        words[13] -= words[13] % 10;
        auto saved = thPracParam;
        if (configure(words, count)) {
            auto& ui = THGuiPrac::singleton();
            auto& p = thPracParam;
            *ui.mMode = p.mode;
            *ui.mStage = p.stage;
            *ui.mWarp = *ui.mSection = *ui.mChapter = 0;
            if (p.section >= 10000) {
                *ui.mWarp = 1;
                *ui.mChapter = p.section % 100;
            } else if (p.section) {
                for (int i = 0; i < 2; ++i) {
                    auto& group = th_sections_cba[p.stage][i];
                    for (size_t j = 0; j < std::size(group); ++j)
                        if (group[j] == p.section) { *ui.mWarp = i + 2; *ui.mSection = int(j); }
                }
            }
            *ui.mPhase = p.phase;
            *ui.mDlg = p.dlg;
            *ui.mScore = p.score;
            *ui.mLife = p.life;
            *ui.mLifeFragment = p.life_fragment;
            *ui.mBomb = p.bomb;
            *ui.mBombFragment = p.bomb_fragment;
            *ui.mPower = p.power;
            *ui.mValue = p.value;
            *ui.mGraze = p.graze;
            *ui.mUfoSide = p.ufo_side;
            *ui.mVentra1 = p.ventra_1;
            *ui.mVentra2 = p.ventra_2;
            *ui.mVentra3 = p.ventra_3;
            *ui.mSpPhaseA = p.sp_phase & 1;
            *ui.mSpPhaseB = p.sp_phase & 2;
            *ui.mSpPhase1 = p.phase1;
            *ui.mSpPhase2 = p.phase2;
            *ui.mSpPhase3 = p.phase3;
            *ui.mSpPhase4 = p.phase4;
        }
        thPracParam = std::move(saved);
    }

    void THGuiScene(int scene, int difficulty, int locale)
    {
        gameVisible = scene == 2 || scene == 3;
        Gui::LocaleSet(static_cast<Gui::locale_t>(locale));
        auto& ui = THGuiPrac::singleton();
        if ((scene == 1) != ui.IsOpen()) ui.State(scene == 1 ? 1 : 4, difficulty);
    }

    int THGuiUpdate(int scene, int difficulty, bool ready, int pressed, int repeated, bool retry)
    {
        pressedKeys = pressed;
        repeatedKeys = repeated;
        auto& ui = THGuiPrac::singleton();
        auto& adv = THAdvOptWnd::singleton();
        THGuiRep::singleton().mRepStatus = playback;
        int action = 0;
        if (!adv.IsOpen() && !ImGui::IsAnyItemActive()) {
            if (scene == 1 && ready) {
                if (pressed & 258) { ui.State(4, difficulty); action = 2; }
                else if (pressed & 1) { ui.State(3, difficulty); action = 1; }
            } else if (scene == 2 && !playback && retry && g_fast_re_opt.enable_fast_retry) action = 3;
        }
        const auto restore = replayToolState();
        GameGuiBegin(IMPL_DRAW_DATA, !adv.IsOpen());
        ui.Update();
        namespace mobile = eagler::thprac::mobile;
        mobile::poll();
        if (!mobile::enabled) {
            THOverlay::singleton().Update();
            TH12InGameInfo::singleton().Update();
        } else if (mobile::visible) {
            const auto panel = [](mobile::Panel id, const char* title, ImVec2 pos, ImVec2 size, auto body) {
                ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
                ImGui::SetNextWindowSize(size, ImGuiCond_Always);
                if (mobile::begin(id, title, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize,
                                  Gui::LocaleGet())) body();
                ImGui::End();
            };
            panel(mobile::Cheats,"Mod Menu###th12-thprac-overlay",{8,8},{370,440},
                [] { THOverlay::singleton().OnContentUpdate(); });
            panel(mobile::Advanced,"Advanced Options###th12-thprac-advanced",{404,8},{820,880},
                [&] { adv.ContentUpdate(); });
            if (gameVisible) panel(mobile::Information,"Tracker###th12-thprac-tracker",{850,630},{420,310},
                [] { TH12InGameInfo::singleton().OnContentUpdate(); });
        }
        adv.FpsUpd();
        auto p = ImGui::GetOverlayDrawList();
        // in case boss movedown do not disabled when playing normal games
        {
            if (THAdvOptWnd::singleton().forceBossMoveDown) {
                auto sz = ImGui::CalcTextSize(S(TH_BOSS_FORCE_MOVE_DOWN));
                p->AddRectFilled({ 120.0f, 0.0f }, { sz.x + 120.0f, sz.y }, 0xFFCCCCCC);
                p->AddText({ 120.0f, 0.0f }, 0xFFFF0000, S(TH_BOSS_FORCE_MOVE_DOWN));
            }
        }

        if (gameVisible) SSS::SSS_Update(12, { th12::px / 128.f, th12::py / 128.f });
        if (g_adv_igi_options.show_keyboard_monitor && gameVisible) {
            g_adv_igi_options.keyboard_style.size = { 40.0f, 40.0f };
            KeysHUD(12, { 1280.0f, 0.0f }, { 835.0f, 0.0f }, g_adv_igi_options.keyboard_style);
        }
        if (gameVisible && g_show_bullet_hitbox) {
            p->PushClipRect({64,32},{832,928});
            for (auto& i : g_th12_laser_hit_draw_vec) {
                p->AddQuadFilled(i.posA, i.posB, i.posC, i.posD, 0x88CC0000);
                p->AddQuad(i.posA, i.posB, i.posC, i.posD, 0xCCFFFFFF);
            }
            p->PopClipRect();
        }
        RenderLockTimer(p);
        GameUpdateOuter(p, 12);
        const bool capture = mobile::enabled ? mobile::captures_advanced(false) : THAdvOptWnd::StaticUpdate();
        GameGuiEnd(capture || ui.IsOpen());
        GameGuiRender(IMPL_DRAW_DATA);
        if (playback) restoreTools(restore);
        return action;
    }

}
#endif
}
