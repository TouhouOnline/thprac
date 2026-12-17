#include "thprac_games.h"
#include "thprac_utils.h"
#include "Thprac.hpp"
#include "hooks.hpp"
#include <algorithm>
#include <array>


namespace THPrac {
namespace TH143 {
    THPRAC_NOINLINE void THGuiUpdate();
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
            mInfItems.SetTextOffsetRel(x_offset_1, x_offset_2);
            mTimeLock.SetTextOffsetRel(x_offset_1, x_offset_2);
            mElBgm.SetTextOffsetRel(x_offset_1, x_offset_2);
        }
        virtual void OnContentUpdate() override
        {
            mMuteki();
            mInfItems();
            mTimeLock();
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
    public:
        Gui::GuiHotKey mMuteki { TH_MUTEKI, "F1", VK_F1 };
        Gui::GuiHotKey mInfItems { TH_INFITEMS, "F2", VK_F2 };
        Gui::GuiHotKey mTimeLock { TH_TIMELOCK, "F3", VK_F3 };

        void Reset()
        {
            Close();
            mMenu.Toggle(false);
            mMuteki.Toggle(false);
            mInfItems.Toggle(false);
            mTimeLock.Toggle(false);
        }
        Gui::GuiHotKey mElBgm { TH_EL_BGM, "F7", VK_F7 };
    };

    class THAdvOptWnd : public Gui::GameGuiWnd {
        // Option Related Functions
    private:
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
        SINGLETON(THAdvOptWnd)
    public:
        THAdvOptWnd() noexcept
        {
            SetWndFlag(ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove);
            SetFade(0.8f, 0.8f);
            SetStyle(ImGuiStyleVar_WindowRounding, 0.0f);
            SetStyle(ImGuiStyleVar_WindowBorderSize, 0.0f);
            OnLocaleChange();

            FpsInit();

        }

    protected:
        virtual void OnLocaleChange() override
        {
            SetTitle(S(TH_SPELL_PRAC));
            switch (Gui::LocaleGet()) {
            case Gui::LOCALE_ZH_CN:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_EN_US:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            case Gui::LOCALE_JA_JP:
                SetSizeRel(1.0f, 1.0f);
                SetPosRel(0.0f, 0.0f);
                SetItemWidthRel(-0.075f);
                SetAutoSpacing(true);
                break;
            default:
                break;
            }
        }
        virtual void OnContentUpdate() override
        {
            ImGui::TextUnformatted(S(TH_ADV_OPT));
            ImGui::Separator();
            ImGui::BeginChild("Adv. Options", ImVec2(0.0f, 0.0f));

            if (BeginOptGroup<TH_GAME_SPEED>()) {
                if (GameFPSOpt(mOptCtx))
                    FpsSet();
                EndOptGroup();
            }

            AboutOpt();
            ImGui::EndChild();
            ImGui::SetWindowFocus();
        }

    public:
        adv_opt_ctx mOptCtx;
    };
    bool UpdateAdvOptWindow()
    {
        auto* advOptWnd = &THAdvOptWnd::singleton();
        if (Gui::GetChordPressed(Gui::GetAdvancedMenuChord())) {
            if (advOptWnd->IsOpen())
                advOptWnd->Close();
            else
                advOptWnd->Open();
        }
        advOptWnd->Update();

        return advOptWnd->IsOpen();
    }

    THPRAC_NOINLINE void THGuiUpdate()
    {
        GameGuiBegin(IMPL_DRAW_DATA);
        THOverlay::singleton().Update();
        GameGuiEnd(UpdateAdvOptWindow());
        GameGuiRender(IMPL_DRAW_DATA);
    }

    // 0044f272 selects the active phase after the hit effect and sound.
    MOD_HOOK(stage::playerDie, MODIFY_ASSIGNMENT, "phase", 1)
    int th143_muteki(int phase)
    {
        return *THOverlay::singleton().mMuteki ? 1 : phase;
    }

    // The primary skills share the use decrement. The secondary skills also
    // increment the attempt counter and start the HUD animation on every use.
    MOD_HOOK(stage::skillConsume, CANCEL_IF)
    bool th143_primary_items()
    {
        return *THOverlay::singleton().mInfItems;
    }

    MOD_HOOK(stage::skillSecondaryBegin, GUARD_WRITE, "skillSecondaryUses", "--")
    bool th143_secondary_items()
    {
        return !*THOverlay::singleton().mInfItems;
    }

    // 0041894d and 004215c8 leave the animation and lifetime clocks running.
    MOD_HOOK(stage::spellTick, GUARD_WRITE, "spellBonus", "=")
    bool th143_spell_bonus()
    {
        return !*THOverlay::singleton().mTimeLock;
    }

    MOD_HOOK(stage::enemyAdvanceClocks, GUARD_WRITE, "current", "++")
    bool th143_phase_clock()
    {
        return !*THOverlay::singleton().mTimeLock;
    }

    bool THGuiCreate(int locale)
    {
        if (!g_gameGuiContext) {
            InitHook(143);
            if (!GameGuiInit(Gui::INGAGME_INPUT_NONE, 0, 0)) {
                ImGui::DestroyContext(g_gameGuiContext);
                g_gameGuiContext = nullptr;
                return false;
            }
        }
        Gui::LocaleSet(static_cast<Gui::locale_t>(locale));
        Gui::MenuChordInitArrays();
        THOverlay::singleton();
        THAdvOptWnd::singleton();
        return true;
    }

    // The Web shell reads and restores the actual widgets, including changes
    // made by pointer input. The ABI has no independent set of patch flags.
    extern "C" {
    int thprac_flags()
    {
        if (!enabled) return 0;
        auto& menu = THOverlay::singleton();
        return int(*menu.mMuteki) | (int(*menu.mInfItems) << 1) | (int(*menu.mTimeLock) << 2);
    }
    void thprac_set_flags(int value)
    {
        if (!enabled) return;
        auto& menu = THOverlay::singleton();
        menu.mMuteki.Toggle(value & 1);
        menu.mInfItems.Toggle(value & 2);
        menu.mTimeLock.Toggle(value & 4);
    }
    int thprac_windows()
    {
        if (!enabled) return 0;
        return int(THOverlay::singleton().IsOpen()) | (int(THAdvOptWnd::singleton().IsOpen()) << 1);
    }
    void thprac_blur();
    void thprac_enable(int on)
    {
        if (!on && enabled) {
            thprac_blur();
            THOverlay::singleton().Reset();
            THAdvOptWnd::singleton().Close();
        }
        enabled = on && THGuiCreate(locale);
    }
    const int* thprac_speed()
    {
        static std::array<int, 4> result;
        if (enabled) {
            const auto& ctx = THAdvOptWnd::singleton().mOptCtx;
            result = {ctx.fps, ctx.fps_replay_slow, ctx.fps_replay_fast, ctx.fps_debug_acc};
        } else {
            result = {60, 15, 480, 0};
        }
        return result.data();
    }
    void thprac_set_speed(int normal, int slow, int fast, int debug)
    {
        if (!enabled) return;
        auto& ctx = THAdvOptWnd::singleton().mOptCtx;
        ctx.fps = std::clamp(normal, 60, 6000);
        ctx.fps_dbl = 1.0 / ctx.fps;
        ctx.fps_replay_slow = std::clamp(slow, 1, 60);
        ctx.fps_replay_fast = std::clamp(fast, 60, 1260);
        ctx.fps_debug_acc = debug != 0;
    }
    }
}
}
