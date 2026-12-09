//
// Created by 荆荣 on 2025/8/9.
//

#ifndef IRCA_TRANSMITTER_H
#define IRCA_TRANSMITTER_H
#include <jni.h>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <array>
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include "Config.h"
#include "LocalRoute.h"
typedef unsigned int u32;

struct cJSON;

typedef struct FrameData
{
    u32 hidPad = 0xfff;
    u32 touchScreenState = 0x2000000;
    u32 circlePadState = 0x7ff7ff;
    u32 irButtonsState = 0;
    u32 cppState = 0x80800081;
    u32 interfaceButtons = 0;
}FrameData;

class Transmitter {

public:
#ifdef UNIT_TESTING
    friend class TransmitterTestAccess;
#endif
    static Transmitter *_singleton;
    enum RetVal {OK, NOK};
    static Transmitter* GetInstance();
    static Transmitter* CreateInstance(struct android_app *app);
    void DestroyInstance();
    void TaskLoop();
    void LoadConfig();
    RetVal SaveConfig();
    void SendFrame();
    void HandleInputEvent();
    void HandleKeyEvent(GameActivityKeyEvent* keyEvent);
    void HandleMotionEvent(GameActivityMotionEvent* motionEvent);
    void SetDefaultConfigValue();
    void SetDefaultKeyMapValue();
    INPUT_KEY_INDEX GetInputKeyIndex(GameActivityKeyEvent* keyEvent);
    void KeyEventToFrameData();
    void MotionEventToFrameData();
    void OutputKeyIndexToFrameData(N3DS_KEY_INDEX outIndex);
    void ParseJsonConfig(cJSON *root);
    void GenerateFrame();
    RetVal GetCfgIP(char *buffer, size_t size);
    void SetCfgIP(const char* ip);
    void SetLocalInterfaces(const std::vector<std::string>& names);
    void SetInvertAB(bool flg);
    bool GetInvertAB();
    void SetInvertXY(bool flg);
    bool GetInvertXY();
    void SetKeyMapMode(int mode);
    int GetKeyMapMode();
    void SetSwapJoysticks(bool flg);
    bool GetSwapJoysticks();
    void SetRightStickMode(int mode);
    int GetRightStickMode();
    void SetDisableCStick(bool disabled);
    bool GetDisableCStick();
    void SetInvertY(bool inverted);
    bool GetInvertY();
    void SetInvertCppY(bool inverted);
    bool GetInvertCppY();
    void SetStickRangePercent(int tenths);
    int GetStickRangePercent();
    void SetCppRangePercent(int tenths);
    int GetCppRangePercent();
    void SetStickRange(int range);
    int GetStickRange();
    void SetCppRange(int range);
    int GetCppRange();
    void SelectKeyMapping(int n3dsTarget, int physicalIndex);
    std::string GetInputMonitor();
    void SetKeyMapping(int inputIdx, int targetIdx);
    int GetKeyMapping(int inputIdx);
    void EnterKeyCapture(int n3dsKeyIndex);
    void ExitKeyCapture();
    void ResolveKeyConflict(bool accept, int sessionId);
    int GetCaptureSessionId();
    void ResetKeyMapping();
    void SetPowerMap(bool flg);
    bool GetPowerMap();
    void SetPowerOffMap(bool flg);
    bool GetPowerOffMap();
private:
    Transmitter(struct android_app *app);
    ~Transmitter();
private:
    struct android_app *mApp;
    N3DS_KEY_INDEX mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
    INPUT_KEY_INDEX mConflictInputIdx = INPUT_KEY_INDEX_INVALID;
    N3DS_KEY_INDEX mConflictOldN3dsIdx = N3DS_KEY_INDEX_INVALID;
    int mCaptureSessionId = 0;
    int mConflictSessionId = 0;
    // Capture callbacks may synchronously query mappings on the UI thread.
    std::recursive_mutex mCaptureMutex;
    bool IsCapturableKey(INPUT_KEY_INDEX idx);
    INPUT_KEY_INDEX FindPhysKeyForN3dsKey(N3DS_KEY_INDEX n3dsKey,
                                            INPUT_KEY_INDEX skipIdx = INPUT_KEY_INDEX_INVALID);
    void ProcessMotionCapture(int& hx, int& hy, int& lt, int& rt);
    bool ProcessKeyCapture(GameActivityKeyEvent* keyEvent, INPUT_KEY_INDEX inIndex);
    void PrepareStickOutput();
    void UpdateInputMonitor();
    void TrySendFrame();
    void CloseSocket();
    void RestoreKeyMappings(cJSON* root);
    void ApplyDisabledMappings();
    void SetQuickSwap(INPUT_KEY_INDEX firstInput, INPUT_KEY_INDEX secondInput,
                      N3DS_KEY_INDEX firstOutput, N3DS_KEY_INDEX secondOutput, bool enabled);
    std::mutex mInputOptionsMutex;
    std::mutex mMonitorMutex;
    std::string mLastButtonEvent = "-", mLastAxisEvent = "-";
    struct InputMonitorState {
        std::string lastButton = "-", lastAxis = "-", held = "-", sent = "-";
        AxisValue axes[MAX_JOYSTICK_INDEX] = {};
    };
    InputMonitorState mMonitorState;
    std::array<bool, MAX_INPUT_KEY_INDEX> mRawHeld = {};
    std::array<int, 2> mHatDirections = {};
    bool mDisabledOutputs[MAX_N3DS_KEY_INDEX] = {};
    AxisValue mOutputAxes[MAX_JOYSTICK_INDEX] = {};
    u32 mSyntheticOutputs = 0;
    int mOutputStickRange = 1488, mOutputCppRange = 127;
    using clock = std::chrono::steady_clock;
    decltype(clock::now()) mLastSendTime;
    Config mCfg;
    KEY_STATE mKeysState[MAX_INPUT_KEY_INDEX];
    AxisValue mJoystick[MAX_JOYSTICK_INDEX];
    FrameData mFrameData;
    char mFrameBuffer[20];
    int mSock;
    LocalRouteResolver mRouteResolver;
    LocalRoute mSocketRoute;
    std::vector<std::string> mLocalInterfaces;
    uint64_t mLocalInterfacesVersion = 0;
    uint64_t mAppliedInterfacesVersion = UINT64_MAX;
};

#endif //IRCA_TRANSMITTER_H
