#pragma once

#include "thprac_gui_components.h"
#include "thprac_igi_key_render.h"
#include "thprac_games_SSS.h"

#include <vector>
#include <unordered_map>
#include <optional>
#ifdef THPRAC_PORTABLE
#include <cmath>
#include <span>
#include <cstring>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>
#endif
#define BOSS_MOVE_DOWN_RANGE_INIT 0.5

struct IDirect3DDevice8;

namespace THPrac {
    void GameUpdateInner(int gamever);
    void GameUpdateOuter(ImDrawList* p, int ver);
    void FastRetry(int thprac_mode);

#ifdef THPRAC_PORTABLE
    // Pause the sequence without leaving sustained notes in the output device.
    template<class Send>
    void SilenceMidiChannels(Send send)
    {
        for (int channel = 0; channel < 16; ++channel) {
            send(0xb0 | channel, 0x7b, 0); // All Notes Off
            send(0xb0 | channel, 0x79, 0); // Reset All Controllers
        }
    }

#ifdef THPRAC_DRAW_TEXTURES
    struct DrawImage {
        int width, height;
        unsigned char* pixels;
        unsigned serial;
    };
#endif
    void ReleaseImage(ImTextureID texture);
    ImTextureID ReadImage(const char* fileName, const unsigned char* srcData, size_t srcSz, ImVec2* sizeOut = nullptr);
    void ReleaseCursor();
#else
    ImTextureID ReadImage(DWORD dxVer, DWORD device, LPCSTR name, LPCSTR srcData, size_t srcSz);

#endif
    struct AdvancedGameOptions
    {
        int th18_cards[6] = {0}; // card for st1,2,3,4,5,7
        bool try_inner_patch = false;

        bool th18_force_card = false;
        bool disable_master_autoly = false;
        bool enable_lock_timer_autoly = false;
        bool map_inf_life_to_no_continue = true;
        bool th06_bg_fix = false;
        bool th06_fix_seed = false;
        int32_t th06_seed = 0; // to match imgui
        bool th06_pauseBGM = false;
        bool th06_disable_drop_rank = false;
        bool th06_showRank = false;
        bool th06_showBossLifeThreshold = false;
        bool th06_show_hitbox = false;
        bool th06_showRepMarker = false;
        bool th06_autoname = false;
        bool th06_show_grey_item = false;
        char th06_autoname_name[12] = {0};
        bool th07_save_score_always = false;
        bool th08_forceLS = false;
        bool th10_show_point_item = false;
        bool th11_showHint = false;
        bool th13_showHits = false;
        bool th13_showTranceMeter = false;
        bool th13_showSpiritCount = false;
        bool th13_showHitBar = false;
        bool th13_disable_miss_trance = false;
        bool th14_showBonus = false;
        bool th14_showItemsCount = false;
        bool th14_fixMarisaBug = false;
        bool th14_showDropBar = false;
        bool th14_laserRepRepair = false;
        bool th15_showShootingDownRate = false;
        bool th16_uncap_score = false;
        bool th16_fix_crash = false;
        bool th17_uncap_score = false;
        bool show_keyboard_monitor = false;
        bool th10_ud_Replay = false;
        bool th12_chromatic_ufo = false;
        bool th18_card_activated_count = false;

        bool th20_piv_overflow_fix = false;
        bool th20_piv_uncap = false;
        bool th20_score_uncap = false;
        bool th20_fake_unlock_stone = false;
        bool th20_fix_bullet_hitbox = false;
        bool th20_decrease_graze_effect = false;
        bool th20_lv_lock = false;
        KeyRectStyle keyboard_style;
    };
    extern AdvancedGameOptions g_adv_igi_options;
#ifndef THPRAC_PORTABLE

struct Float2 {
    float x;
    float y;
};
    
struct Float3 {
    float x;
    float y;
    float z;
};

struct Timer {
    int32_t previous;
    int32_t current;
    float current_f;
    float* __game_speed__disused;
    uint32_t control;
};

struct Timer19 {
    int32_t previous;
    int32_t current;
    float current_f;
    uint32_t scale_table_index;
    uint32_t flags;
};

struct Timer20 {
    int32_t prev;
    int32_t cur;
    float cur_f;
    uint32_t control;
};

template<typename T>
struct ThList {
    T* entry;
    ThList<T>* next;
    ThList<T>* prev;
    ThList<T>* __seldom_used;
};

#pragma region Gui Wrapper

#endif
enum game_gui_impl {
#ifdef THPRAC_PORTABLE
    IMPL_SDL_GL,
    IMPL_DRAW_DATA
#else
    IMPL_WIN32_DX8,
    IMPL_WIN32_DX9
#endif
};
#ifdef THPRAC_PORTABLE
void InitHook(int ver);
extern ImGuiContext* g_gameGuiContext;
bool GameGuiInit(Gui::ingame_input_gen_t input_gen, intptr_t reg1, intptr_t reg2, intptr_t reg3 = 0);
#else
void SetDpadHook(uintptr_t addr, size_t instr_len);
    void GameGuiInit(game_gui_impl impl, int device, int hwnd_addr,
    Gui::ingame_input_gen_t input_gen, int reg1, int reg2, int reg3 = 0,
    int wnd_size_flag = -1, float x = 640.0f, float y = 480.0f);
#endif
extern int GameGuiProgress;
void GameGuiBegin(game_gui_impl impl, bool game_nav = true);
void GameGuiEnd(bool draw_cursor = false);
void GameGuiRender(game_gui_impl impl);
#pragma endregion

#pragma region Advanced Options Menu

struct adv_opt_ctx {
#ifdef THPRAC_PORTABLE
    bool refreshSpeed = false;
    bool freeSpeed = false;
#endif
    int fps_status = 0;
    int fps = 60;
    double fps_dbl = 1.0 / 60.0;
    int fps_replay_slow = 0;
    int fps_replay_fast = 0;
    int fps_debug_acc = 0;
    uintptr_t vpatch_base = 0;

    std::wstring data_rec_dir;

    bool all_clear_bonus = false;

#ifndef THPRAC_PORTABLE
    typedef bool __stdcall oilp_set_fps_t(int fps);
    oilp_set_fps_t* oilp_set_game_fps = NULL;
    oilp_set_fps_t* oilp_set_replay_skip_fps = NULL;
    oilp_set_fps_t* oilp_set_replay_slow_fps = NULL;

    typedef void __stdcall oilp_set_renderer_t(void (*updatefunc)());
    oilp_set_renderer_t* oilp_set_renderer = NULL;
#endif
};

#ifndef THPRAC_PORTABLE
void MsgBox(UINT type, const char* title, const char* msg, const char* msg2 = nullptr, HWND owner = nullptr);
void OILPInit(adv_opt_ctx& ctx);
#endif
void CenteredText(const char* text, float wndX);
float GetRelWidth(float rel);
float GetRelHeight(float rel);
#ifndef THPRAC_PORTABLE
void CalcFileHash(const wchar_t* file_name, uint64_t hash[2]);
#endif
template <th_glossary_t name, bool default_expand = true>
static bool BeginOptGroup()
{
    static bool group_status = default_expand;
    ImGui::SetNextItemOpen(group_status);
    group_status = ImGui::CollapsingHeader(Gui::LocaleGetStr(name), ImGuiTreeNodeFlags_None);
    if (group_status)
        ImGui::Indent();
    return group_status;
}
inline void EndOptGroup()
{
    ImGui::Unindent();
}
#ifdef THPRAC_PORTABLE
using FPSHelperCallback = void(int32_t);
#else
typedef void __stdcall FPSHelperCallback(int32_t);
#endif
int FPSHelper(adv_opt_ctx& ctx, bool repStatus, bool vpFast, bool vpSlow, FPSHelperCallback* callback);
bool GameFPSOpt(adv_opt_ctx& ctx, bool replay = true);
bool GameplayOpt(adv_opt_ctx& ctx);
void AboutOpt(const char* thanks_text = nullptr);
void InGameReactionTestOpt();
void InfLifeOpt();
void DisableKeyOpt();
void KeyHUDOpt();

#pragma endregion

#pragma region Game BGM

// TODO: Should bgm_cmd be removed?
template <
    uintptr_t play_addr,
    uintptr_t stop_addr,
    uintptr_t pause_addr,
    uintptr_t resume_addr,
    uintptr_t caller_addr>
static bool ElBgmTest(bool hotkey_status, bool practice_status,
    uintptr_t retn_addr, [[maybe_unused]] int32_t bgm_cmd, int32_t bgm_param, uintptr_t caller)
{
    static bool mElStatus { false };
    static int mLockBgmId { -1 };

    bool hotkey = hotkey_status;
    bool is_practice = practice_status;

    switch (retn_addr) {
    case play_addr:
        if (caller == caller_addr) {
            if (mLockBgmId == -1)
                mLockBgmId = bgm_param;
            if (mLockBgmId != bgm_param) {
                mLockBgmId = -1;
                mElStatus = 0;
            } else if (!mElStatus && hotkey) {
                mElStatus = 1;
                return false;
            }
        }
        if (mLockBgmId >= 0 && mLockBgmId != bgm_param) {
            mLockBgmId = -1;
            mElStatus = 0;
        }
        break;
    case stop_addr:
        if (mLockBgmId >= 0) {
            mLockBgmId = -1;
            // Quitting or disabled
            if (!is_practice || !hotkey)
                mElStatus = 0;
        }
        break;
    case pause_addr:
        if (mLockBgmId >= 0) {
            if (hotkey)
                mElStatus = 1;
            else
                mElStatus = 0;
        }
        break;
    case resume_addr:
        if (mLockBgmId >= 0) {
            if (!mElStatus && hotkey) {
                mElStatus = 1;
                return false;
            }
        }
        break;
    default:
        break;
    }

    return mElStatus;
}

// TODO: Should bgm_cmd be removed?
template <
    uintptr_t play_addr,
    uintptr_t play_addr_2,
    uintptr_t stop_addr,
    uintptr_t pause_addr,
    uintptr_t resume_addr,
    uintptr_t caller_addr>
static bool ElBgmTestTemp(bool hotkey_status, bool practice_status,
    uintptr_t retn_addr, [[maybe_unused]] int32_t bgm_cmd, int32_t bgm_param, uintptr_t caller)
{
    static bool mElStatus { false };
    static int mLockBgmId { -1 };

    bool hotkey = hotkey_status;
    bool is_practice = practice_status;

    switch (retn_addr) {
    case play_addr:
    case play_addr_2:
        if (caller == caller_addr) {
            if (mLockBgmId == -1)
                mLockBgmId = bgm_param;
            if (mLockBgmId != bgm_param) {
                mLockBgmId = -1;
                mElStatus = 0;
            } else if (!mElStatus && hotkey) {
                mElStatus = 1;
                return false;
            }
        }
        if (mLockBgmId >= 0 && mLockBgmId != bgm_param) {
            mLockBgmId = -1;
            mElStatus = 0;
        }
        break;
    case stop_addr:
        if (mLockBgmId >= 0) {
            mLockBgmId = -1;
            // Quitting or disabled
            if (!is_practice || !hotkey)
                mElStatus = 0;
        }
        break;
    case pause_addr:
        if (mLockBgmId >= 0) {
            if (hotkey)
                mElStatus = 1;
            else
                mElStatus = 0;
        }
        break;
    case resume_addr:
        if (mLockBgmId >= 0) {
            if (!mElStatus && hotkey) {
                mElStatus = 1;
                return false;
            }
        }
        break;
    default:
        break;
    }

    return mElStatus;
}

#pragma endregion

#pragma region Replay System

#ifdef THPRAC_PORTABLE
bool ReplaySaveParam(std::vector<uint8_t>& file, const std::string& param, size_t fileLimit = UINT32_MAX);
bool ReplayLoadParam(std::span<const uint8_t> file, std::string& param);

template<class Param, class Chapters, class Appearance, class Type>
bool ReplayLoadParam(std::span<const uint8_t> file, Param& destination, const char (&magic)[5],
                     const Chapters& chapters, const Appearance& appearance, const Type& type,
                     int variantStage = -1, bool spellPractice = false)
{
    if (file.size() < 16 || std::memcmp(file.data(), magic, 4)) return false;
    if (std::memcmp(magic, "T6RP", 4) && std::memcmp(magic, "T7RP", 4)) {
        uint32_t offset;
        std::memcpy(&offset, file.data() + 12, 4);
        if (offset < 0x24) return false;
    }
    std::string json;
    Param candidate{};
    if (!ReplayLoadParam(file, json) || !candidate.ReadJson(json)) return false;
    const auto valid = [&] {
        if (!candidate.mode) return true;
        if (candidate.mode == 2) return spellPractice && !candidate.section && !candidate.stage;
        const auto stage = static_cast<size_t>(candidate.stage);
        const auto id = candidate.section;
        if (candidate.mode != 1 || stage >= std::size(chapters) || id < 0) return false;
        if (!id) return true;
        if (id >= 10000) {
            const auto& count = chapters[stage];
            return size_t(id - 10000) / 100 == stage + 1 &&
                   id % 100 > 0 && id % 100 <= count[0] + count[1];
        }
        const auto contains = [&](const auto& table) {
            for (size_t i = 0; i < std::size(table); ++i) {
                if (i != stage && (candidate.stage != variantStage || i < std::size(chapters))) continue;
                for (const auto& group : table[i])
                    for (const auto entry : group)
                        if (entry == id) return true;
            }
            return false;
        };
        return contains(appearance) || contains(type);
    };
    if (!valid()) return false;
    destination = std::move(candidate);
    return true;
}

#else
typedef void*(__cdecl* p_malloc)(size_t size);

enum class ReplayClearResult { Cleared, NoParams, Error };
bool ReplaySaveParam(const wchar_t* rep_path, const std::string& param);
bool ReplayLoadParam(const wchar_t* rep_path, std::string& param);
ReplayClearResult ReplayClearParam(const wchar_t* rep_path);
bool CloneReplayWithParams(const std::wstring& rep_path, const std::string& param, const wchar_t* gameId, HWND window);
#endif

#pragma endregion

#pragma region Json

#define ParseJson()                                \
    Reset();                                       \
    rapidjson::Document param;                     \
    if (param.Parse(json.c_str()).HasParseError() || !param.IsObject()) \
        return false;
#define CreateJson()           \
    rapidjson::Document param; \
    param.SetObject();         \
    auto& jalloc = param.GetAllocator();
#define ReturnJson()                                       \
    rapidjson::StringBuffer sb;                            \
    rapidjson::Writer<rapidjson::StringBuffer> writer(sb); \
    param.Accept(writer);                                  \
    return sb.GetString();
#define ForceJsonValue(value_name, comparator)                             \
    if (!param.HasMember(#value_name) || param[#value_name] != comparator) \
        return false;
#ifdef THPRAC_PORTABLE
// T6RP / T7RP used a nested JSON envelope before switching to the
// original flat THPracParam payload. Only the old wire format clamps values.
// The caller checks the outer game name before extracting its parameters.
template<class Document>
bool ReadLegacyPractice(Document& param, int lastStage)
{
    if (!param.HasMember("schema")) return !param.HasMember("params");
    const auto& schema = param["schema"];
    if ((schema != "thprac/portable-replay/1" && schema != "eagler-touhou/thprac-replay/1" &&
         schema != "eagler-touhou/thprac-session/1") ||
        !param.HasMember("params") || !param["params"].IsObject()) return false;
    Document body;
    body.CopyFrom(param["params"], body.GetAllocator());
    if (body.HasMember("game") && body["game"] != param["game"]) return false;
    for (auto field : {"dlg", "rankLock"})
        if (body.HasMember(field) && !body[field].IsBool()) return false;
    struct Limit { const char* key; int64_t high; };
    const Limit limits[] {
        {"mode", 1}, {"stage", lastStage}, {"section", 19999}, {"phase", 64}, {"frame", INT32_MAX},
        {"score", 9999999990LL}, {"life", 8}, {"bomb", 8}, {"power", 128}, {"graze", 99999},
        {"point", 9999}, {"point_total", 9999}, {"point_stage", 9999}, {"cherry", 9999990},
        {"cherryMax", 9999990}, {"cherryPlus", 50000}, {"spellBonus", 30}, {"rank", 99}, {"fakeType", 4}
    };
    for (auto [key, high] : limits) {
        if (!body.HasMember(key)) continue;
        auto& value = body[key];
        if (!value.IsInt64()) return false;
        const auto number = value.GetInt64();
        value.SetInt64(number < 0 ? 0 : number > high ? high : number);
    }
    param.Swap(body);
    return true;
}

template<class T, class Value>
bool ReadReplayNumber(T& target, const Value& value)
{
    if constexpr (std::is_same_v<T, bool>) {
        if (value.IsBool()) {
            target = value.GetBool();
            return true;
        }
    }
    if (!value.IsNumber()) return false;
    if constexpr (std::is_floating_point_v<T>) {
        const auto n = value.GetDouble();
        if (!(n >= std::numeric_limits<T>::lowest() && n <= (std::numeric_limits<T>::max)()))
            return false;
        target = static_cast<T>(n);
    } else if constexpr (std::is_signed_v<T>) {
        if (!value.IsInt64() || value.GetInt64() < std::numeric_limits<T>::lowest() ||
            value.GetInt64() > (std::numeric_limits<T>::max)()) return false;
        target = static_cast<T>(value.GetInt64());
    } else {
        if (!value.IsUint64() || value.GetUint64() > (std::numeric_limits<T>::max)()) return false;
        target = static_cast<T>(value.GetUint64());
    }
    return true;
}
#define GetJsonValue(value_name) \
    if (param.HasMember(#value_name) && !ReadReplayNumber(value_name, param[#value_name])) return false;
#else
#define GetJsonValue(value_name)                                       \
    if (param.HasMember(#value_name) && param[#value_name].IsNumber()) \
        value_name = (decltype(value_name))param[#value_name].GetDouble();
#endif
#define GetJsonValueEx(value_name, type)                               \
    if (param.HasMember(#value_name) && param[#value_name].Is##type()) \
        value_name = (decltype(value_name))param[#value_name].Get##type();
#define AddJsonValue(value_name)                                           \
    {                                                                      \
        rapidjson::Value __key_##value_name(#value_name, jalloc);          \
        rapidjson::Value __value_##value_name(value_name);                 \
        param.AddMember(__key_##value_name, __value_##value_name, jalloc); \
    }
#define AddJsonValueEx(value_name, ...)                                    \
    {                                                                      \
        rapidjson::Value __key_##value_name(#value_name, jalloc);          \
        rapidjson::Value __value_##value_name(__VA_ARGS__);                \
        param.AddMember(__key_##value_name, __value_##value_name, jalloc); \
    }

#ifdef THPRAC_PORTABLE
#define GetJsonArray(value_name, value_len)                                                      \
    if (param.HasMember(#value_name)) {                                                          \
        const auto& values = param[#value_name];                                                 \
        if (!values.IsArray() || values.Size() > (value_len)) return false;                      \
        for (rapidjson::SizeType i = 0; i < values.Size(); ++i)                                 \
            if (!ReadReplayNumber(value_name[i], values[i])) return false;                       \
    }
#else
#define GetJsonArray(value_name, value_len)                                                        \
    {                                                                                              \
        if (param.HasMember(#value_name) && param[#value_name].IsArray())                          \
            for (size_t i = 0; i < std::min(param[#value_name].Size(), value_len); i++)            \
                if (param[#value_name][i].IsNumber())                                              \
                    value_name[i] = (decltype(+value_name[i]))(param[#value_name][i].GetDouble()); \
    }

#endif
#define GetJsonArray2D(value_name, outer_len, inner_len)                                               \
    {                                                                                                  \
        if (param.HasMember(#value_name) && param[#value_name].IsArray())                              \
            for (size_t i = 0; i < std::min(param[#value_name].Size(), outer_len); i++)                \
                if (param[#value_name][i].IsArray())                                                   \
                    for (size_t j = 0; j < std::min(param[#value_name][i].Size(), inner_len); j++)     \
                        if (param[#value_name][i][j].IsNumber())                                       \
                            value_name[i][j] = (decltype(+value_name[i][j]))                           \
                                (param[#value_name][i][j].GetDouble());                                \
    }

#define GetJsonVectorArray(value_name, processor)                                                                       \
    {                                                                                                                   \
        if (param.HasMember(#value_name) && param[#value_name].IsArray()) {                                             \
            if (param[#value_name].Size() > std::size(value_name)) return false;                                        \
            for (rapidjson::SizeType arr_i = 0; arr_i < param[#value_name].Size(); arr_i++) {                           \
                const rapidjson::Value& vector = param[#value_name][arr_i];                                             \
                if (vector.IsArray()) {                                                                                 \
                    for (auto& e : vector.GetArray()) {                                                                 \
                        auto __processor = [&](const rapidjson::Value& el)                                              \
                            -> std::optional<typename std::remove_reference_t<decltype(value_name[arr_i])>::value_type> \
                                processor;                                                                              \
                        auto __result = __processor(e);                                                                 \
                        if (__result.has_value())                                                                       \
                            value_name[arr_i].push_back(*__result);                                                     \
                    }                                                                                                   \
                }                                                                                                       \
            }                                                                                                           \
        }                                                                                                               \
    }

#define AddJsonArray(value_name, value_len)                                \
    {                                                                      \
        rapidjson::Value __key_##value_name(#value_name, jalloc);          \
        rapidjson::Value __value_##value_name(rapidjson::kArrayType);      \
        __value_##value_name.SetArray();                                   \
        for (int i = 0; i < value_len; i++)                                \
            __value_##value_name.PushBack(value_name[i], jalloc);          \
        param.AddMember(__key_##value_name, __value_##value_name, jalloc); \
    }

#define AddJsonArray2D(value_name, outer_len, inner_len)                   \
    {                                                                      \
        rapidjson::Value __key_##value_name(#value_name, jalloc);          \
        rapidjson::Value __outer_##value_name(rapidjson::kArrayType);      \
        for (int i = 0; i < outer_len; i++) {                              \
            rapidjson::Value __inner_##value_name(rapidjson::kArrayType);  \
            for (int j = 0; j < inner_len; j++) {                          \
                __inner_##value_name.PushBack(value_name[i][j], jalloc);   \
            }                                                              \
            __outer_##value_name.PushBack(__inner_##value_name, jalloc);   \
        }                                                                  \
        param.AddMember(__key_##value_name, __outer_##value_name, jalloc); \
    }
#define AddJsonVectorArray(value_name, processor)                                          \
    {                                                                                      \
        rapidjson::Value json_##value_name(rapidjson::kArrayType);                         \
        for (size_t arr_i = 0; arr_i < std::size(value_name); ++arr_i) {                  \
            rapidjson::Value vectorArray(rapidjson::kArrayType);                           \
            for (auto& e : value_name[arr_i]) {                                            \
                rapidjson::Value elArray(rapidjson::kArrayType);                           \
                auto __processor = [&](auto& el) -> rapidjson::Value processor;            \
                vectorArray.PushBack(__processor(e), jalloc);                              \
            }                                                                              \
            json_##value_name.PushBack(vectorArray, jalloc);                               \
        }                                                                                  \
        param.AddMember(rapidjson::Value(#value_name, jalloc), json_##value_name, jalloc); \
    }

#pragma endregion

#pragma region Config Codes

template <size_t maxLen = 12>
const char* GetTrimmedClipboardText()
{
    const char* clipboardText = ImGui::GetClipboardText();
    if (!clipboardText)
        return "";

    static char trimmed[maxLen + 1];

    const char* start = clipboardText;
    while (*start == ' ')
        ++start;

    const size_t len = strlen(start);
    const size_t copyLen = len > maxLen ? maxLen : len;
    memcpy(trimmed, start, copyLen);
    trimmed[copyLen] = '\0';

    return trimmed;
}

bool ValidateConfigCode(const char* input, size_t length = 12);
#pragma endregion

#pragma region Virtual File System
class VFile {
public:
    VFile() = default;
#ifdef THPRAC_PORTABLE
    bool valid = true;
    struct WriteRange {
        uint8_t* file;
        size_t offset, length;
        bool field;
    };
    std::vector<WriteRange>* writes = nullptr;
    bool writingField = false;
#endif

    void SetFile(void* buffer, size_t size)
    {
#ifdef THPRAC_PORTABLE
        if (!buffer && size) valid = false;
#endif
        mBuffer = (uint8_t*)buffer;
        mSize = size;
        mPos = 0;
    }
    void SetPos(size_t pos)
    {
        if (pos >= mSize) {
#ifdef THPRAC_PORTABLE
            valid = false;
#endif
            return;
        }
        mPos = pos;
    }
    size_t GetPos()
    {
        return mPos;
    }

    void Write(const char* data);
#ifdef THPRAC_PORTABLE
    void Write(const void* data, size_t length);
    VFile& operator<<(const char* text)
    {
        Write(text);
        return *this;
    }
#else
    void Write(void* data, unsigned int length);
#endif
    void Read(void* buffer, unsigned int length);

    template <typename T>
    VFile& operator<<(T data)
    {
#ifdef THPRAC_PORTABLE
        Write(&data, sizeof(T));
#else
        *(T*)(mBuffer + mPos) = data;
        mPos += sizeof(T);
#endif
        return *this;
    }
    template <typename T>
    VFile& operator>>(T& data)
    {
        Read(&data, sizeof(T));
        return *this;
    }
#ifdef THPRAC_PORTABLE
    template <typename Offset, typename T>
    VFile& operator<<(std::pair<Offset, T> data)
#else
    template <typename T>
    VFile& operator<<(std::pair<size_t, T> data)
#endif
    {
        SetPos(data.first);
#ifdef THPRAC_PORTABLE
        writingField = true;
#endif
        operator<<(data.second);
#ifdef THPRAC_PORTABLE
        writingField = false;
#endif
        return *this;
    }
#ifndef THPRAC_PORTABLE
    template <typename T>
    VFile& operator<<(std::pair<int, T> data)
    {
        SetPos(data.first);
        operator<<(data.second);
        return *this;
    }
    template <>
    VFile& operator<< <const char*>(const char* data)
    {
        Write(data);
        return *this;
    }

#endif
private:
#ifdef THPRAC_PORTABLE
    bool CanTransfer(const void* data, size_t length)
    {
        if (mPos > mSize || length > mSize - mPos || (length && (!data || !mBuffer)))
            valid = false;
        return valid && length != 0;
    }
#endif
    uint8_t* mBuffer = nullptr;
    size_t mSize = 0;
    size_t mPos = 0;
};

#ifndef THPRAC_PORTABLE
// Typedef
enum VFS_TYPE {
    VFS_TH11,
    VFS_TH08,
    VFS_TH07,
    VFS_TH06,
};
typedef void* (*vfs_listener)(const char* file_name, int32_t* file_size, int unk, void* buffer);

// API
void VFSHook(VFS_TYPE type, void* addr);
void VFSAddListener(const char* file_name, vfs_listener onCall, vfs_listener onLoad);
void* VFSOriginal(const char* file_name, int32_t* file_size, int32_t is_file);

#pragma endregion

#pragma region Memory Helper

template <typename R = size_t>
inline R GetMemContent(uintptr_t addr)
{
    return *(R*)addr;
}
template <typename R = size_t, typename... OffsetArgs>
inline R GetMemContent(uintptr_t addr, size_t offset, OffsetArgs... remaining_offsets)
{
    return GetMemContent<R>(((uintptr_t) * (R*)addr) + offset, remaining_offsets...);
}

template <typename R = uintptr_t>
inline R GetMemAddr(uintptr_t addr)
{
    return (R)addr;
}
template <typename R = uintptr_t, typename... OffsetArgs>
inline R GetMemAddr(uintptr_t addr, size_t offset, OffsetArgs... remaining_offsets)
{
    return GetMemAddr<R>(((uintptr_t) * (R*)addr) + offset, remaining_offsets...);
}

template <typename R = size_t>
inline std::pair<R, bool> GetMemContent_s(uintptr_t addr)
{
    if (addr == 0)
        return { R {}, false  };
    return *(R*)addr;
}
template <typename R = size_t, typename... OffsetArgs>
inline std::pair<R,bool> GetMemContent_s(uintptr_t addr, size_t offset, OffsetArgs... remaining_offsets)
{
    if (addr==0)
        return { R {}, false };
    uintptr_t next_ptr = (uintptr_t)*(R*)addr;
    if (next_ptr == 0)
        return { R {}, false };
    return GetMemContent_s<R>(next_ptr + offset, remaining_offsets...);
}

template <typename R = uintptr_t>
inline std::pair<R, bool> GetMemAddr_s(uintptr_t addr)
{
    if (addr == 0)
        return { 0, false };
    return { (R) addr, true };
}
template <typename R = uintptr_t, typename... OffsetArgs>
inline std::pair<R,bool> GetMemAddr_s(uintptr_t addr, size_t offset, OffsetArgs... remaining_offsets)
{
    if (addr == 0)
        return {0,false};
    uintptr_t next_ptr = (uintptr_t)*(R*)addr;
    if (next_ptr == 0)
        return { 0, false };
    return GetMemAddr_s<R>(next_ptr + offset, remaining_offsets...);
}

// Code by zero318 (https://github.com/zero318)
#if __clang__ && NDEBUG
// Clang in release mode can optimize uses of this into doing nothing.
// So something like calling a __fastcall function and passing UNUSED_DWORD
// for the first parameter will compile into nothing being done with the ecx
// register at all! Meanwhile, MSVC in release mode will create an actual
// uninitialized variable on the stack, and move it into ecx. In fact, it will
// create a new stack variable for *every* use of UNUSED_DWORD and UNUSED_FLOAT
// So MSVC just gets 0 values for these. Same for debug mode to pass runtime
// checks, and to avoid actually generating this function even in debug mode.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wuninitialized"
template <typename T>
static inline constexpr T garbage_value(void)
{
    T garbage;
    return garbage;
}
#define GARBAGE_VALUE(type) garbage_value<type>()
#define UNUSED_DWORD (GARBAGE_VALUE(int32_t))
#define UNUSED_FLOAT (GARBAGE_VALUE(float))
#pragma clang diagnostic pop
#else
#define UNUSED_DWORD 0
#define UNUSED_FLOAT 0.0f
#endif
// ---


#pragma endregion

#endif

#pragma region ECL Helper

class ECLHelper : public VFile {
public:
    ECLHelper() = default;

#ifdef THPRAC_PORTABLE
    void SetBaseAddr(std::span<std::span<uint8_t>> files)
    {
        mPtrToBuffer = files;
        SetFile(0);
    }
    void SetFile(unsigned int ordinal)
    {
        if (ordinal >= mPtrToBuffer.size()) {
            valid = false;
            return;
        }
        const auto file = mPtrToBuffer[ordinal];
        VFile::SetFile(file.data(), file.size());
    }

private:
    std::span<std::span<uint8_t>> mPtrToBuffer;
#else
    void SetBaseAddr(void* addr)
    {
        mPtrToBuffer = (uint8_t*)addr;
        VFile::SetFile((uint8_t*)(*(uint32_t*)addr), 0x99999);
    }
    void SetFile(unsigned int ordinal)
    {
        VFile::SetFile((uint8_t*)(*(uint32_t*)(mPtrToBuffer + ordinal * 4)), 0x99999);
    }

private:
    uint8_t* mPtrToBuffer = nullptr;
#endif
};

template <typename T>
inline std::pair<size_t, T> ECLX(size_t pos, T data)
{
    return std::make_pair(pos, data);
}

typedef void (*ecl_patch_func)(ECLHelper& ecl);

#pragma endregion

#ifndef THPRAC_PORTABLE
#pragma region Quick Config

typedef void __stdcall QuickCfgHotkeyCallback(std::string&, bool);
int QuickCfg(const char* game, QuickCfgHotkeyCallback* callback);
bool QuickCfgHintText(bool reset = false);

#pragma endregion

#endif

#pragma region Rounding

/** round n down to nearest multiple of m */
inline long RoundDown(long n, long m)
{
    return n >= 0 ? (n / m) * m : ((n - m + 1) / m) * m;
}

/** round n up to nearest multiple of m */
inline long RoundUp(long n, long m)
{
    return n >= 0 ? ((n + m - 1) / m) * m : (n / m) * m;
}

/* normalize float value to [-pi, pi] range */
/* ...why not */
inline float NormRad(float a)
{
    constexpr float PI = 3.14159265358979323846f;
    constexpr float TWO_PI = 2.0f * PI;
    return std::remainderf(a, TWO_PI);
}

#pragma endregion

#ifndef THPRAC_PORTABLE
#pragma region ECL Warp
struct ecl_write_t {
    uint32_t off = 0;
    std::vector<uint8_t> bytes;
    void apply(uint8_t* start)
    {
        for (unsigned int i = 0; i < bytes.size(); i++) {
            start[off + i] = bytes[i];
        }
    }
};

struct ecl_jump_t {
    uint32_t off;
    uint32_t dest;
    uint32_t at_frame;
    uint32_t ecl_time;
};

struct section_param_t;

struct stage_warps_t {
    const char* label;
    enum {
        TYPE_NONE,
        TYPE_SLIDER,
        TYPE_COMBO
    } type;
    std::vector<section_param_t> section_param;
};

struct section_param_t {
    const char* label;
    std::unordered_map<std::string, std::vector<ecl_jump_t>> jumps;
    std::unordered_map<std::string, std::vector<ecl_write_t>> writes;
    std::optional<stage_warps_t> phases;
};

typedef uint8_t* ecl_get_sub_t(const char* name, uintptr_t user_param);

uint8_t* ThModern_ECLGetSub(const char* name, uintptr_t param);

void StageWarpsRender(stage_warps_t& warps, std::vector<unsigned int>& out_warp, size_t level);
void StageWarpsApply(stage_warps_t& warps, std::vector<unsigned int>& in_warp, ecl_get_sub_t* ecl_get_sub, uintptr_t ecl_get_sub_param, size_t level);
#pragma endregion

#pragma region Game State
// GameState_Assert:
// ---
// Check if the game's own state is in order. Returns true if it is.
// Otherwise it will display a message box. If the user clicks "No",
// the function will terminate the current process. If the user
// clicks "Yes", the function will return false to signal to the caller
// that the assertion failed, but that the user wishes to proceed anyways
bool GameState_Assert(bool cond);

#pragma endregion
#endif
}