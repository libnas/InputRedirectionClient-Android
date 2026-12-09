//
// Created by 荆荣 on 2025/8/9.
//

#include "Transmitter.h"
#include <unistd.h>
#include <fcntl.h>
#include <string>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <sstream>
#include "JNIAdapt.h"
#include "AndroidOut.h"
#include "cJSON.h"

namespace {
// Migrate old integer hardware ranges to 0.1% ticks, preserving an exact
// hardware value when a neighboring tick can do so. Retain the resulting
// percentage as the canonical value on subsequent saves and loads.
int percentFromLegacyRange(int range, int fullRange)
{
    int64_t rounded=(static_cast<int64_t>(range)*RANGE_PERCENT_SCALE+fullRange/2)/fullRange;
    int percent=static_cast<int>(std::max<int64_t>(RANGE_PERCENT_MIN,
        std::min<int64_t>(RANGE_PERCENT_SCALE,rounded)));
    if(fullRange*percent/RANGE_PERCENT_SCALE != range) {
        // A neighboring 0.1% tick can preserve a legacy integer exactly even
        // when the numerically nearest tick would floor it one unit lower.
        for(int neighbor : {percent+1,percent-1})
            if(neighbor >= RANGE_PERCENT_MIN && neighbor <= RANGE_PERCENT_SCALE &&
               fullRange*neighbor/RANGE_PERCENT_SCALE == range)
                return neighbor;
    }
    return percent;
}

int savedInputSchemaVersion(const cJSON* root)
{
    const cJSON* version=cJSON_GetObjectItem(root,"version");
    return cJSON_IsNumber(version) ? version->valueint : 1;
}
int normalizeSavedInput(int input,int version)
{
    // Older schemas stored physical button indices rather than their stable Android keycodes.
    if(version < 2 && input >= 19 && input <= 22) return INPUT_KEY_INDEX_UP+input-19;
    if(version < 3) {
        if(input == 16) return INPUT_KEY_INDEX_INVALID;
        if(input == 17 || input == 18) --input;
    }
    return input >= 0 && input < MAX_INPUT_KEY_INDEX ? input : INPUT_KEY_INDEX_INVALID;
}
bool isProtectedOutput(int output)
{
    return output == N3DS_KEY_INDEX_POWER || output == N3DS_KEY_INDEX_SHUTDOWN;
}
bool isProtectedInput(int input)
{
    return input == INPUT_KEY_INDEX_SHARE || input == INPUT_KEY_INDEX_SCRSHOT;
}
std::array<int,MAX_N3DS_KEY_INDEX> canonicalMappings(const cJSON* root)
{
    std::array<int,MAX_N3DS_KEY_INDEX> result;
    result.fill(-2); // Absent preserves defaults; -1 explicitly has no source.
    std::array<int,MAX_INPUT_KEY_INDEX> owner,priority;
    owner.fill(-1); priority.fill(-1);
    const int version=savedInputSchemaVersion(root);
    const bool legacy=version < 2;
    const cJSON* type=cJSON_GetObjectItem(root,"ctrlType");
    bool preferOldScan=legacy && cJSON_IsNumber(type) && type->valueint == 1;
    const cJSON* mappings=cJSON_GetObjectItem(root,"keyMappings");
    const cJSON* disabled=cJSON_GetObjectItem(root,"disabledOutputs");
    for(int out=0;out<MAX_N3DS_KEY_INDEX;++out) {
        if(isProtectedOutput(out)) continue;
        if(cJSON_IsTrue(cJSON_GetObjectItem(disabled,gN3DsKeyTab[out].name))) {
            result[out]=-1;
            continue;
        }
        const cJSON* value=cJSON_GetObjectItem(mappings,gN3DsKeyTab[out].name);
        if(!cJSON_IsNumber(value) || value->valuedouble != value->valueint) continue;
        int old=value->valueint;
        if(old == -1) { result[out]=-1; continue; }
        int input=normalizeSavedInput(old,version);
        if(input == INPUT_KEY_INDEX_INVALID || isProtectedInput(input)) {
            result[out]=-1;
            continue;
        }
        bool oldScan=legacy && old >= 19 && old <= 22;
        bool oldGeneric=legacy && old >= INPUT_KEY_INDEX_UP && old <= INPUT_KEY_INDEX_RIGHT;
        int rank=oldScan ? (preferOldScan?2:1) : oldGeneric ? (preferOldScan?1:2) : 2;
        int previous=owner[input];
        if(previous != -1 && rank <= priority[input]) {
            result[out]=-1;
            continue;
        }
        if(previous != -1) result[previous]=-1;
        owner[input]=out; priority[input]=rank; result[out]=input;
    }
    result[N3DS_KEY_INDEX_POWER]=INPUT_KEY_INDEX_SHARE;
    result[N3DS_KEY_INDEX_SHUTDOWN]=-1;
    return result;
}
cJSON* canonicalMappingObject(const cJSON* root)
{
    if(!cJSON_IsObject(cJSON_GetObjectItem(root,"keyMappings"))) return nullptr;
    auto mappings=canonicalMappings(root);
    cJSON* object=cJSON_CreateObject();
    for(int out=0;out<MAX_N3DS_KEY_INDEX;++out)
        if(mappings[out] != -2) cJSON_AddNumberToObject(object,gN3DsKeyTab[out].name,mappings[out]);
    return object;
}
}

#define LOG_TAG "IRC"

extern std::string gCfgPath;
Transmitter* Transmitter::_singleton = nullptr;

Transmitter::Transmitter(struct android_app *app)
{
    ALOGD("Transmitter: initializing.");
    if(nullptr == app)
    {
        ALOGF("app is nullptr. Abort.");
    }
    mApp = app;
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_X);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_Y);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_Z);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_RZ);
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_HAT_X); //xbox left ←(-1) →(1)
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_HAT_Y); //xbox left ↑(-1) ↓(1)
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_BRAKE); //xbox LT
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_GAS); //xbox RT
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_RX); // alternate right-stick axis
    GameActivityPointerAxes_enableAxis(AMOTION_EVENT_AXIS_RY); // alternate right-stick axis

    //init keys state
    for(auto i=0;i<MAX_INPUT_KEY_INDEX;++i)
    {
        mKeysState[i] = KEY_STATE_UP;
    }
    for(auto i=0;i<MAX_JOYSTICK_INDEX;++i)
    {
        mJoystick[i].x = 0.0f;
        mJoystick[i].y = 0.0f;
    }

    mSock = -1;
    mLastSendTime = clock::now();
    LoadConfig();
    GenerateFrame(); // initialize mFrameBuffer with neutral frame before first SendFrame
    ALOGD("Transmitter: Finish initialization.");
}

Transmitter::~Transmitter()
{
    CloseSocket();
}

Transmitter *Transmitter::CreateInstance(struct android_app *app) {
    if(nullptr == _singleton)
        _singleton = new Transmitter(app);
    return _singleton;
}

Transmitter *Transmitter::GetInstance()
{
    return _singleton;
}

void Transmitter::DestroyInstance()
{
    Transmitter* old = _singleton;
    _singleton = nullptr;
    delete old;
}

void Transmitter::SetDefaultConfigValue()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    strncpy(mCfg.ip, "192.168.100.100", CONFIG_IP_MAX_LEN - 1);
    mCfg.ip[CONFIG_IP_MAX_LEN - 1] = '\0';
    mCfg.gamepadCfg.deadZone[JOYSTICK_L] = 0.05f;
    mCfg.gamepadCfg.deadZone[JOYSTICK_R] = 0.05f;
    mCfg.gamepadCfg.keyMapMode = KEYMAP_MODE_SIMPLE;
    mCfg.gamepadCfg.shutKeys[0] = INPUT_KEY_INDEX_L3;
    mCfg.gamepadCfg.shutKeys[1] = INPUT_KEY_INDEX_R3;
    mCfg.gamepadCfg.swapJoysticks = false;
    mCfg.gamepadCfg.rightStickMode = 0;
    mCfg.gamepadCfg.disableCStick = false;
    mCfg.gamepadCfg.invertY = false;
    mCfg.gamepadCfg.invertCppY = false;
    mCfg.gamepadCfg.stickRangePercentTenths = RANGE_PERCENT_SCALE;
    mCfg.gamepadCfg.cppRangePercentTenths = RANGE_PERCENT_SCALE;
    std::fill(std::begin(mDisabledOutputs), std::end(mDisabledOutputs), false);
    mCfg.gamepadCfg.invertAB = false;
    mCfg.gamepadCfg.invertXY = false;
    mCfg.gamepadCfg.mapPower = false;
    mCfg.gamepadCfg.mapShut = false;
    SetDefaultKeyMapValue();
}

void Transmitter::SetDefaultKeyMapValue()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    for(auto i=0; i<MAX_INPUT_KEY_INDEX; ++i)
    {
        switch(i)
        {
            case INPUT_KEY_INDEX_A:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_A;
                break;
            case INPUT_KEY_INDEX_B:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_B;
                break;
            case INPUT_KEY_INDEX_X:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_X;
                break;
            case INPUT_KEY_INDEX_Y:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_Y;
                break;
            case INPUT_KEY_INDEX_RB:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_R;
                break;
            case INPUT_KEY_INDEX_LB:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_L;
                break;
            case INPUT_KEY_INDEX_RT:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_ZR;
                break;
            case INPUT_KEY_INDEX_LT:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_ZL;
                break;
            case INPUT_KEY_INDEX_SELECT:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_SELECT;
                break;
            case INPUT_KEY_INDEX_START:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_START;
                break;
            case INPUT_KEY_INDEX_UP:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_UP;
                break;
            case INPUT_KEY_INDEX_DOWN:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_DOWN;
                break;
            case INPUT_KEY_INDEX_RIGHT:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_RIGHT;
                break;
            case INPUT_KEY_INDEX_LEFT:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_LEFT;
                break;
            case INPUT_KEY_INDEX_R3:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_INVALID;
                break;
            case INPUT_KEY_INDEX_L3:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_INVALID;
                break;
            case INPUT_KEY_INDEX_SHARE:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_POWER;
                break;
            case INPUT_KEY_INDEX_SCRSHOT:
                mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_POWER;
                break;
            default:
                ALOGE("Invalid index %d", i);
                break;
        }
    }
}

void Transmitter::ParseJsonConfig(cJSON *root)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    cJSON *ip = cJSON_GetObjectItem(root, "ip");
    if(cJSON_IsString(ip) && ip->valuestring)
        strncpy(mCfg.ip, ip->valuestring, CONFIG_IP_MAX_LEN - 1);

    cJSON *kmm = cJSON_GetObjectItem(root, "keyMapMode");
    if(cJSON_IsNumber(kmm)) SetKeyMapMode(kmm->valueint);

    cJSON *swj = cJSON_GetObjectItem(root, "swapJoysticks");
    if(cJSON_IsBool(swj)) SetSwapJoysticks(cJSON_IsTrue(swj));

    // Saved custom mappings already include quick swaps; restore their flags
    // without applying the same transformation again.
    const bool savedCustomMappings = mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_CUSTOM &&
            cJSON_IsObject(cJSON_GetObjectItem(root,"keyMappings"));
    cJSON *iab = cJSON_GetObjectItem(root, "invertAB");
    if(cJSON_IsBool(iab)) {
        if(savedCustomMappings) mCfg.gamepadCfg.invertAB = cJSON_IsTrue(iab);
        else SetInvertAB(cJSON_IsTrue(iab));
    }

    cJSON *ixy = cJSON_GetObjectItem(root, "invertXY");
    if(cJSON_IsBool(ixy)) {
        if(savedCustomMappings) mCfg.gamepadCfg.invertXY = cJSON_IsTrue(ixy);
        else SetInvertXY(cJSON_IsTrue(ixy));
    }

    cJSON *option = cJSON_GetObjectItem(root, "rightStickMode");
    if(cJSON_IsNumber(option)) SetRightStickMode(option->valueint);
    option = cJSON_GetObjectItem(root, "disableCStick");
    if(cJSON_IsBool(option)) SetDisableCStick(cJSON_IsTrue(option));
    option = cJSON_GetObjectItem(root, "invertY");
    if(cJSON_IsBool(option)) SetInvertY(cJSON_IsTrue(option));
    option = cJSON_GetObjectItem(root, "invertCppY");
    if(cJSON_IsBool(option)) SetInvertCppY(cJSON_IsTrue(option));
    option = cJSON_GetObjectItem(root, "stickRangePercentTenths");
    if(option) {
        if(cJSON_IsNumber(option) && std::isfinite(option->valuedouble) && option->valuedouble == option->valueint)
            SetStickRangePercent(option->valueint);
    } else {
        option = cJSON_GetObjectItem(root, "stickRange");
        if(cJSON_IsNumber(option) && std::isfinite(option->valuedouble) && option->valuedouble >= 0)
            SetStickRange(option->valueint);
    }
    option = cJSON_GetObjectItem(root, "cppRangePercentTenths");
    if(option) {
        if(cJSON_IsNumber(option) && std::isfinite(option->valuedouble) && option->valuedouble == option->valueint)
            SetCppRangePercent(option->valueint);
    } else {
        option = cJSON_GetObjectItem(root, "cppRange");
        if(cJSON_IsNumber(option) && std::isfinite(option->valuedouble) && option->valuedouble >= 0)
            SetCppRange(option->valueint);
    }

    cJSON* disabled = cJSON_GetObjectItem(root, "disabledOutputs");
    if(cJSON_IsObject(disabled))
        for(int i=0;i<MAX_N3DS_KEY_INDEX;++i) {
            cJSON* value=cJSON_GetObjectItem(disabled,gN3DsKeyTab[i].name);
            if(cJSON_IsBool(value)) mDisabledOutputs[i]=cJSON_IsTrue(value);
        }

    const int version=savedInputSchemaVersion(root);
    cJSON* ck1=cJSON_GetObjectItem(root,"comboKey1");
    cJSON* ck2=cJSON_GetObjectItem(root,"comboKey2");
    if(cJSON_IsNumber(ck1)) mCfg.gamepadCfg.shutKeys[0]=static_cast<INPUT_KEY_INDEX>(normalizeSavedInput(ck1->valueint,version));
    if(cJSON_IsNumber(ck2)) mCfg.gamepadCfg.shutKeys[1]=static_cast<INPUT_KEY_INDEX>(normalizeSavedInput(ck2->valueint,version));
    if(mCfg.gamepadCfg.shutKeys[0] == mCfg.gamepadCfg.shutKeys[1])
        mCfg.gamepadCfg.shutKeys[1]=INPUT_KEY_INDEX_INVALID;
    if(mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_CUSTOM) RestoreKeyMappings(root);

    cJSON *mp = cJSON_GetObjectItem(root, "mapPower");
    if(cJSON_IsBool(mp)) SetPowerMap(cJSON_IsTrue(mp));

    cJSON *ms = cJSON_GetObjectItem(root, "mapShut");
    if(cJSON_IsBool(ms)) SetPowerOffMap(cJSON_IsTrue(ms));


}

void Transmitter::LoadConfig()
{
    ALOGD("%s: loading config.", __FUNCTION__);
    SetDefaultConfigValue();

    std::string jsonPath = gCfgPath + "/config.json";

    /* Try JSON config */
    auto fd = open(jsonPath.c_str(), O_RDONLY);
    if(fd >= 0)
    {
        off_t sz = lseek(fd, 0, SEEK_END);
        if(sz > 0 && sz < CONFIG_FILE_MAX_SIZE)
        {
            lseek(fd, 0, SEEK_SET);
            char *buf = (char*)malloc((size_t)sz + 1);
            if(buf)
            {
                ssize_t n = read(fd, buf, sz);
                if(n == sz)
                {
                    buf[sz] = '\0';
                    cJSON *root = cJSON_Parse(buf);
                    if(root)
                    {
                        ParseJsonConfig(root);
                        cJSON_Delete(root);
                        free(buf);
                        close(fd);
                        mCfg.ip[CONFIG_IP_MAX_LEN - 1] = '\0';
                        ALOGD("%s: OK (json), ip=%s", __FUNCTION__, mCfg.ip);
                        return;
                    }
                    ALOGE("Failed to parse JSON config.");
                    cJSON_Delete(root);
                }
                free(buf);
            }
        }
        close(fd);
        ALOGE("Failed to read JSON config, using defaults.");
    }

    /* Save defaults on first run */
    ALOGD("No config file, using defaults.");
    SaveConfig();
}

Transmitter::RetVal Transmitter::SaveConfig()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    std::string jsonPath = gCfgPath + "/config.json";
    std::string tmpPath = jsonPath + ".tmp";

    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "version", CONFIG_JSON_VERSION);
    cJSON_AddStringToObject(root, "ip", mCfg.ip);
    cJSON_AddNumberToObject(root, "keyMapMode", mCfg.gamepadCfg.keyMapMode);
    {
        std::lock_guard<std::mutex> lock(mInputOptionsMutex);
        cJSON_AddBoolToObject(root, "swapJoysticks", mCfg.gamepadCfg.swapJoysticks);
        cJSON_AddNumberToObject(root, "rightStickMode", mCfg.gamepadCfg.rightStickMode);
        cJSON_AddBoolToObject(root, "disableCStick", mCfg.gamepadCfg.disableCStick);
        cJSON_AddBoolToObject(root, "invertY", mCfg.gamepadCfg.invertY);
        cJSON_AddBoolToObject(root, "invertCppY", mCfg.gamepadCfg.invertCppY);
        cJSON_AddNumberToObject(root, "stickRangePercentTenths", mCfg.gamepadCfg.stickRangePercentTenths);
        cJSON_AddNumberToObject(root, "cppRangePercentTenths", mCfg.gamepadCfg.cppRangePercentTenths);
        // Derived fields let older builds read the same configuration.
        cJSON_AddNumberToObject(root, "stickRange", STICK_RANGE_FULL*mCfg.gamepadCfg.stickRangePercentTenths/RANGE_PERCENT_SCALE);
        cJSON_AddNumberToObject(root, "cppRange", CPP_RANGE_FULL*mCfg.gamepadCfg.cppRangePercentTenths/RANGE_PERCENT_SCALE);
    }
    cJSON_AddBoolToObject(root, "invertAB", GetInvertAB());
    cJSON_AddBoolToObject(root, "invertXY", GetInvertXY());
    cJSON_AddNumberToObject(root, "comboKey1", static_cast<int>(mCfg.gamepadCfg.shutKeys[0]));
    cJSON_AddNumberToObject(root, "comboKey2", static_cast<int>(mCfg.gamepadCfg.shutKeys[1]));
    cJSON_AddBoolToObject(root, "mapPower", mCfg.gamepadCfg.mapPower);
    cJSON_AddBoolToObject(root, "mapShut", mCfg.gamepadCfg.mapShut);

    cJSON* disabled=cJSON_CreateObject();
    for(int i=0;i<MAX_N3DS_KEY_INDEX;++i)
        cJSON_AddBoolToObject(disabled,gN3DsKeyTab[i].name,mDisabledOutputs[i]);
    cJSON_AddItemToObject(root,"disabledOutputs",disabled);

    cJSON *keyMappings = cJSON_CreateObject();
    for(int i = 0; i < MAX_N3DS_KEY_INDEX; ++i)
    {
        const char* n3dsName = gN3DsKeyTab[i].name;
        int physIdx = -1;
        for(int j = 0; j < MAX_INPUT_KEY_INDEX; ++j)
        {
            if(mCfg.gamepadCfg.targetKeyIndex[j] == i)
            {
                physIdx = j;
                break;
            }
        }
        cJSON_AddNumberToObject(keyMappings, n3dsName, physIdx);
    }
    // Keep the custom profile when saving unrelated settings from Simple mode.
    if(mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_SIMPLE) {
        int oldFd=open(jsonPath.c_str(),O_RDONLY);
        if(oldFd >= 0) {
            off_t size=lseek(oldFd,0,SEEK_END);
            if(size > 0 && size < CONFIG_FILE_MAX_SIZE) {
                lseek(oldFd,0,SEEK_SET);
                std::string contents(static_cast<size_t>(size),'\0');
                if(read(oldFd,&contents[0],size) == size) {
                    cJSON* previous=cJSON_Parse(contents.c_str());
                    cJSON* canonical=canonicalMappingObject(previous);
                    if(canonical) { cJSON_Delete(keyMappings); keyMappings=canonical; }
                    cJSON_Delete(previous);
                }
            }
            close(oldFd);
        }
    }
    cJSON_AddItemToObject(root, "keyMappings", keyMappings);


    char *jsonStr = cJSON_Print(root);
    cJSON_Delete(root);
    if(!jsonStr) return NOK;

    auto fd = open(tmpPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if(fd < 0)
    {
        ALOGE("Failed to open temp config file. %s", strerror(errno));
        cJSON_free(jsonStr);
        return NOK;
    }

    ssize_t len = (ssize_t)strlen(jsonStr);
    ssize_t n = write(fd, jsonStr, len);
    close(fd);
    cJSON_free(jsonStr);

    if(n != len)
    {
        ALOGE("Failed to write config (wrote %zd of %zd bytes). %s", n, len, strerror(errno));
        unlink(tmpPath.c_str());
        return NOK;
    }

    if(rename(tmpPath.c_str(), jsonPath.c_str()) != 0)
    {
        ALOGE("Failed to rename temp config. %s", strerror(errno));
        unlink(tmpPath.c_str());
        return NOK;
    }

    ALOGD("%s: OK", __FUNCTION__);
    return OK;
}

void Transmitter::SendFrame()
{
    TrySendFrame();
    // A blocked destination or failed socket must retain the normal cadence.
    mLastSendTime = clock::now();
}

void Transmitter::CloseSocket()
{
    if (mSock >= 0) close(mSock);
    mSock = -1;
    mSocketRoute = {};
}

void Transmitter::TrySendFrame()
{
    char ip[CONFIG_IP_MAX_LEN];
    {
        std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
        memcpy(ip, mCfg.ip, sizeof(ip));
        ip[sizeof(ip) - 1] = '\0';
        if (mAppliedInterfacesVersion != mLocalInterfacesVersion) {
            mRouteResolver.SetAllowedInterfaces(mLocalInterfaces);
            mAppliedInterfacesVersion = mLocalInterfacesVersion;
        }
    }
    LocalRoute route;
    if (!mRouteResolver.Resolve(ip, route)) {
        CloseSocket();
        return;
    }
    if (mSocketRoute.interfaceIndex != route.interfaceIndex ||
        mSocketRoute.source.s_addr != route.source.s_addr) CloseSocket();
    if (mSock < 0) {
        mSock = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if (mSock < 0) {
            mRouteResolver.Invalidate();
            return;
        }
        sockaddr_in local = {};
        local.sin_family = AF_INET;
        local.sin_addr = route.source;
        if (bind(mSock, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
            CloseSocket();
            mRouteResolver.Invalidate();
            return;
        }
        mSocketRoute = route;
    }

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(N3DS_UDP_PORT);
    addr.sin_addr = route.destination;
    iovec payload = {mFrameBuffer, N3DS_FRAME_SIZE};
    alignas(cmsghdr) unsigned char control[CMSG_SPACE(sizeof(in_pktinfo))] = {};
    msghdr message = {};
    message.msg_name = &addr;
    message.msg_namelen = sizeof(addr);
    message.msg_iov = &payload;
    message.msg_iovlen = 1;
    message.msg_control = control;
    message.msg_controllen = sizeof(control);
    cmsghdr* header = CMSG_FIRSTHDR(&message);
    header->cmsg_level = IPPROTO_IP;
    header->cmsg_type = IP_PKTINFO;
    header->cmsg_len = CMSG_LEN(sizeof(in_pktinfo));
    in_pktinfo info = {};
    info.ipi_ifindex = static_cast<int>(route.interfaceIndex);
    info.ipi_spec_dst = route.source;
    memcpy(CMSG_DATA(header), &info, sizeof(info));
    // Explicit output interface on EVERY datagram. If it disappears or Android
    // cannot route on it, fail; never fall back to the default/mobile network.
    if (sendmsg(mSock, &message, 0) != N3DS_FRAME_SIZE) {
        CloseSocket();
        mRouteResolver.Invalidate();
    }
}

void Transmitter::TaskLoop()
{
    int events;
    while (!mApp->destroyRequested)
    {
        android_poll_source *pSource;
        while(ALooper_pollOnce(2, nullptr, &events,
                               reinterpret_cast<void**>(&pSource)) >= 0)
        {
            if (pSource) {
                pSource->process(mApp, pSource);
            }
        }
        HandleInputEvent();
    }
}

void Transmitter::GenerateFrame()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    mFrameData.hidPad = HID_PAD_NEUTRAL;
    mFrameData.circlePadState = CIRCLE_PAD_NEUTRAL;
    mFrameData.cppState = CPP_STATE_NEUTRAL;
    mFrameData.irButtonsState = 0;
    mFrameData.interfaceButtons = 0;
    mFrameData.touchScreenState = TOUCH_SCREEN_NEUTRAL;

    PrepareStickOutput();
    KeyEventToFrameData();
    MotionEventToFrameData();

    memset(mFrameBuffer, 0, N3DS_FRAME_SIZE);
    memcpy(mFrameBuffer, &mFrameData.hidPad, 4);
    memcpy(mFrameBuffer + 4, &mFrameData.touchScreenState, 4);
    memcpy(mFrameBuffer + 8, &mFrameData.circlePadState, 4);
    memcpy(mFrameBuffer + 12, &mFrameData.cppState, 4);
    memcpy(mFrameBuffer + 16, &mFrameData.interfaceButtons, 4);
    UpdateInputMonitor();

}

INPUT_KEY_INDEX Transmitter::GetInputKeyIndex(GameActivityKeyEvent* keyEvent)
{
    if(keyEvent->scanCode >= GAMEPAD_DPAD_SCAN_UP && keyEvent->scanCode <= GAMEPAD_DPAD_SCAN_RIGHT)
        return static_cast<INPUT_KEY_INDEX>(INPUT_KEY_INDEX_UP+keyEvent->scanCode-GAMEPAD_DPAD_SCAN_UP);
    for(int i=0;i<MAX_INPUT_KEY_INDEX;++i)
        if(gInputKeyTab[i].isScanCode && keyEvent->scanCode == gInputKeyTab[i].keycode)
            return static_cast<INPUT_KEY_INDEX>(i);
    for(int i=0;i<MAX_INPUT_KEY_INDEX;++i)
        if(!gInputKeyTab[i].isScanCode && keyEvent->keyCode == gInputKeyTab[i].keycode)
            return static_cast<INPUT_KEY_INDEX>(i);
    return INPUT_KEY_INDEX_INVALID;
}

void Transmitter::KeyEventToFrameData()
{
    u32 outputs = mSyntheticOutputs;
    for(int i = 0; i < MAX_INPUT_KEY_INDEX; ++i)
    {
        int out = mCfg.gamepadCfg.targetKeyIndex[i];
        if(mKeysState[i] == KEY_STATE_DOWN && out >= 0 && out < MAX_N3DS_KEY_INDEX)
            outputs |= 1u << out;
    }
    INPUT_KEY_INDEX ck1 = mCfg.gamepadCfg.shutKeys[0], ck2 = mCfg.gamepadCfg.shutKeys[1];
    if(ck1 != ck2 && ck1 < MAX_INPUT_KEY_INDEX && ck2 < MAX_INPUT_KEY_INDEX &&
       mKeysState[ck1] == KEY_STATE_DOWN && mKeysState[ck2] == KEY_STATE_DOWN && mCfg.gamepadCfg.mapShut)
        outputs |= 1u << N3DS_KEY_INDEX_SHUTDOWN;
    for(int i = 0; i < MAX_N3DS_KEY_INDEX; ++i)
        if(outputs & (1u << i)) OutputKeyIndexToFrameData(static_cast<N3DS_KEY_INDEX>(i));
}

void Transmitter::OutputKeyIndexToFrameData(N3DS_KEY_INDEX outIndex)
{
    if(outIndex < 0 || outIndex >= MAX_N3DS_KEY_INDEX) return;
    if(outIndex == N3DS_KEY_INDEX_POWER && !mCfg.gamepadCfg.mapPower) return;

    switch(gN3DsKeyTab[outIndex].obj)
    {
        case FIRST:
            mFrameData.hidPad &= ~(1 << gN3DsKeyTab[outIndex].offset);
            break;
        case FOURTH:
            mFrameData.irButtonsState |= 1 << gN3DsKeyTab[outIndex].offset;
            break;
        case FIFTH:
            mFrameData.interfaceButtons |= 1 << gN3DsKeyTab[outIndex].offset;
            break;
        default:
            break;
    }
}

// ---- Capture helpers ----

bool Transmitter::IsCapturableKey(INPUT_KEY_INDEX idx)
{
    return idx >= 0 && idx < MAX_INPUT_KEY_INDEX;
}

INPUT_KEY_INDEX Transmitter::FindPhysKeyForN3dsKey(N3DS_KEY_INDEX n3dsKey,
                                                    INPUT_KEY_INDEX skipIdx)
{
    for(int i = 0; i < MAX_INPUT_KEY_INDEX; ++i)
    {
        if(static_cast<INPUT_KEY_INDEX>(i) == skipIdx) continue;
        if(mCfg.gamepadCfg.targetKeyIndex[i] == n3dsKey)
            return static_cast<INPUT_KEY_INDEX>(i);
    }
    return INPUT_KEY_INDEX_INVALID;
}

// ---- Key capture via HandleKeyEvent ------------------------------------------
bool Transmitter::ProcessKeyCapture(GameActivityKeyEvent* keyEvent, INPUT_KEY_INDEX inIndex)
{
    if(mCaptureTargetN3dsKey == N3DS_KEY_INDEX_INVALID
        || keyEvent->action != AKEY_EVENT_ACTION_DOWN
        || keyEvent->repeatCount != 0)
        return false;

    std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);

    if(mCaptureTargetN3dsKey == N3DS_KEY_INDEX_INVALID) return false;
    if(!IsCapturableKey(inIndex)) return false;

    N3DS_KEY_INDEX oldTarget = mCfg.gamepadCfg.targetKeyIndex[inIndex];

    if(oldTarget == mCaptureTargetN3dsKey)
    {
        N3DS_KEY_INDEX target = mCaptureTargetN3dsKey;
        mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
        callOnCaptureResult(gN3DsKeyTab[target].name,
                            gInputKeyTab[inIndex].name, false, nullptr);
    }
    else if(oldTarget == N3DS_KEY_INDEX_INVALID)
    {
        N3DS_KEY_INDEX target = mCaptureTargetN3dsKey;
        mDisabledOutputs[target] = false;
        mCfg.gamepadCfg.targetKeyIndex[inIndex] = target;

        INPUT_KEY_INDEX oldPhys = FindPhysKeyForN3dsKey(target, inIndex);
        if(oldPhys != INPUT_KEY_INDEX_INVALID)
            mCfg.gamepadCfg.targetKeyIndex[oldPhys] = N3DS_KEY_INDEX_INVALID;

        mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
        SaveConfig();
        callOnCaptureResult(gN3DsKeyTab[target].name,
                            gInputKeyTab[inIndex].name, false, nullptr);
    }
    else
    {
        mConflictInputIdx = inIndex;
        mConflictOldN3dsIdx = oldTarget;
        mConflictSessionId = mCaptureSessionId;
        callOnCaptureResult(gN3DsKeyTab[mCaptureTargetN3dsKey].name,
                            gInputKeyTab[inIndex].name, true,
                            gN3DsKeyTab[oldTarget].name);
    }
    return true;
}

// ---- Motion capture via HandleMotionEvent ------------------------------------
void Transmitter::ProcessMotionCapture(int& hx, int& hy, int& lt, int& rt)
{
    if(mCaptureTargetN3dsKey == N3DS_KEY_INDEX_INVALID) return;

    std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);

    if(mCaptureTargetN3dsKey == N3DS_KEY_INDEX_INVALID) return;

    INPUT_KEY_INDEX capIdx = INPUT_KEY_INDEX_INVALID;
    bool isTrigger = false;

    if(hx == 1 && mKeysState[INPUT_KEY_INDEX_RIGHT] != KEY_STATE_DOWN)
        capIdx = INPUT_KEY_INDEX_RIGHT;
    else if(hx == -1 && mKeysState[INPUT_KEY_INDEX_LEFT] != KEY_STATE_DOWN)
        capIdx = INPUT_KEY_INDEX_LEFT;
    else if(hy == 1 && mKeysState[INPUT_KEY_INDEX_DOWN] != KEY_STATE_DOWN)
        capIdx = INPUT_KEY_INDEX_DOWN;
    else if(hy == -1 && mKeysState[INPUT_KEY_INDEX_UP] != KEY_STATE_DOWN)
        capIdx = INPUT_KEY_INDEX_UP;
    else if(lt > 0 && mKeysState[INPUT_KEY_INDEX_LT] != KEY_STATE_DOWN)
    {
        capIdx = INPUT_KEY_INDEX_LT;
        isTrigger = true;
    }
    else if(rt > 0 && mKeysState[INPUT_KEY_INDEX_RT] != KEY_STATE_DOWN)
    {
        capIdx = INPUT_KEY_INDEX_RT;
        isTrigger = true;
    }

    if(capIdx == INPUT_KEY_INDEX_INVALID) return;

    N3DS_KEY_INDEX oldTarget = mCfg.gamepadCfg.targetKeyIndex[capIdx];

    bool consumed = false;
    if(oldTarget == mCaptureTargetN3dsKey)
    {
        N3DS_KEY_INDEX target = mCaptureTargetN3dsKey;
        mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
        callOnCaptureResult(gN3DsKeyTab[target].name,
                            gInputKeyTab[capIdx].name, false, nullptr);
        consumed = true;
    }
    else if(oldTarget == N3DS_KEY_INDEX_INVALID)
    {
        N3DS_KEY_INDEX target = mCaptureTargetN3dsKey;
        mDisabledOutputs[target] = false;
        mCfg.gamepadCfg.targetKeyIndex[capIdx] = target;

        INPUT_KEY_INDEX oldPhys = FindPhysKeyForN3dsKey(target, capIdx);
        if(oldPhys != INPUT_KEY_INDEX_INVALID)
            mCfg.gamepadCfg.targetKeyIndex[oldPhys] = N3DS_KEY_INDEX_INVALID;

        mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
        SaveConfig();
        callOnCaptureResult(gN3DsKeyTab[target].name,
                            gInputKeyTab[capIdx].name, false, nullptr);
        consumed = true;
    }
    else
    {
        mConflictInputIdx = capIdx;
        mConflictOldN3dsIdx = oldTarget;
        mConflictSessionId = mCaptureSessionId;
        callOnCaptureResult(gN3DsKeyTab[mCaptureTargetN3dsKey].name,
                            gInputKeyTab[capIdx].name, true,
                            gN3DsKeyTab[oldTarget].name);
        consumed = true; // Conflict resolution is still capture, never gameplay input.
    }
    if(consumed)
    {
        if(!isTrigger) { hx = 0; hy = 0; }
        else if(capIdx == INPUT_KEY_INDEX_LT) lt = 0;
        else if(capIdx == INPUT_KEY_INDEX_RT) rt = 0;
    }
}

void Transmitter::HandleKeyEvent(GameActivityKeyEvent* keyEvent)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(keyEvent == nullptr)
    {
        ALOGE("keyEvent is nullptr." );
        return;
    }
    if ((keyEvent->source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD
        || (keyEvent->source & 0x00000201) == 0x00000201)
    {
        ALOGD("keyEvent: keyCode=%d scanCode=%d action=%s", keyEvent->keyCode,
              keyEvent->scanCode,
             (keyEvent->action == AKEY_EVENT_ACTION_DOWN) ? "DOWN" : "UP");
        /* Get input index by KEYCODE */
        auto inIndex = GetInputKeyIndex(keyEvent);
        std::ostringstream eventText;
        eventText << (keyEvent->action == AKEY_EVENT_ACTION_DOWN ? "DOWN " : "UP ")
                  << (inIndex == INPUT_KEY_INDEX_INVALID ? "Unknown" : gInputKeyTab[inIndex].name)
                  << " (device " << keyEvent->deviceId << ", keyCode " << keyEvent->keyCode
                  << ", scanCode " << keyEvent->scanCode << ")";
        mLastButtonEvent = eventText.str();
        if(inIndex != INPUT_KEY_INDEX_INVALID)
            mRawHeld[inIndex] = keyEvent->action == AKEY_EVENT_ACTION_DOWN;
        if(INPUT_KEY_INDEX_INVALID == inIndex)
        {
            ALOGD("Unknown key: keyCode=%d scanCode=%d", keyEvent->keyCode, keyEvent->scanCode);
            return;
        }

        if (ProcessKeyCapture(keyEvent, inIndex)) return;

        mKeysState[inIndex] = keyEvent->action == AKEY_EVENT_ACTION_DOWN?KEY_STATE_DOWN:KEY_STATE_UP;
    }
}

void Transmitter::HandleMotionEvent(GameActivityMotionEvent* motionEvent)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(motionEvent == nullptr)
    {
        ALOGE("motionEvent is nullptr.");
        return;
    }

    if ((motionEvent->source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK)
    {
        mJoystick[JOYSTICK_L].x = GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                       AMOTION_EVENT_AXIS_X);
        mJoystick[JOYSTICK_L].y = -GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                        AMOTION_EVENT_AXIS_Y) /** yAxisMultiplier*/;
        mJoystick[JOYSTICK_R].x = GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                       AMOTION_EVENT_AXIS_Z);
        mJoystick[JOYSTICK_R].y = -GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                        AMOTION_EVENT_AXIS_RZ) /** yAxisMultiplier*/;
        auto direction = [](float v) { return v > 0.5f ? 1 : v < -0.5f ? -1 : 0; };
        int hx = direction(GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0], AMOTION_EVENT_AXIS_HAT_X));
        int hy = direction(GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0], AMOTION_EVENT_AXIS_HAT_Y));
        int lt = static_cast<int>(GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                       AMOTION_EVENT_AXIS_BRAKE) * AXIS_INT_SCALE);
        int rt = static_cast<int>(GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                       AMOTION_EVENT_AXIS_GAS) * AXIS_INT_SCALE);
        /* Fall back to alternate right-stick axes when the standard pair is neutral. */
        if(static_cast<int>(mJoystick[JOYSTICK_R].x * AXIS_INT_SCALE) == 0
           &&  static_cast<int>(mJoystick[JOYSTICK_R].y * AXIS_INT_SCALE) == 0)
        {
            mJoystick[JOYSTICK_R].x = GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                           AMOTION_EVENT_AXIS_RX);
            mJoystick[JOYSTICK_R].y = -GameActivityPointerAxes_getAxisValue(&motionEvent->pointers[0],
                                                                            AMOTION_EVENT_AXIS_RY) /** yAxisMultiplier*/;
        }

        std::ostringstream axisText;
        axisText << "device " << motionEvent->deviceId << ": LX=" << mJoystick[JOYSTICK_L].x
                 << " LY=" << mJoystick[JOYSTICK_L].y << " RX=" << mJoystick[JOYSTICK_R].x
                 << " RY=" << mJoystick[JOYSTICK_R].y << " HAT=" << hx << "," << hy
                 << " LT=" << lt << " RT=" << rt;
        mLastAxisEvent = axisText.str();

        mRawHeld[INPUT_KEY_INDEX_LT]=lt > 0;
        mRawHeld[INPUT_KEY_INDEX_RT]=rt > 0;
        auto before=mHatDirections;
        mHatDirections={hx,hy};
        int capX=hx != before[0] ? hx : 0;
        int capY=hy != before[1] ? hy : 0;
        ProcessMotionCapture(capX,capY,lt,rt);
        auto updateDirection=[this](int before,int now,int accepted,int negative,int positive) {
            if(before == now) return;
            if(before != 0) {
                int old=before < 0 ? negative : positive;
                mRawHeld[old]=false;
                mKeysState[old]=KEY_STATE_UP;
            }
            if(now != 0) {
                int next=now < 0 ? negative : positive;
                mRawHeld[next]=true;
                if(accepted != 0) mKeysState[next]=KEY_STATE_DOWN;
            }
        };
        updateDirection(before[0],hx,capX,INPUT_KEY_INDEX_LEFT,INPUT_KEY_INDEX_RIGHT);
        updateDirection(before[1],hy,capY,INPUT_KEY_INDEX_UP,INPUT_KEY_INDEX_DOWN);
        mKeysState[INPUT_KEY_INDEX_LT]=lt > 0 ? KEY_STATE_DOWN : KEY_STATE_UP;
        mKeysState[INPUT_KEY_INDEX_RT]=rt > 0 ? KEY_STATE_DOWN : KEY_STATE_UP;
    }
}

void Transmitter::HandleInputEvent()
{
    if(mApp == nullptr)
    {
        ALOGF("mApp is not initialized.");
        return;
    }
    android_input_buffer* inputBuffer = android_app_swap_input_buffers(mApp);
    if(inputBuffer != nullptr)
    {
        for(int i=0; i<inputBuffer->keyEventsCount; ++i)
            HandleKeyEvent(&inputBuffer->keyEvents[i]);
        android_app_clear_key_events(inputBuffer);
        for(uint64_t i=0; i<inputBuffer->motionEventsCount; ++i)
            HandleMotionEvent(&inputBuffer->motionEvents[i]);
        android_app_clear_motion_events(inputBuffer);
    }

    // Input events only update state. Both active and idle traffic use the same
    // configured cadence, and each packet contains the latest combined input/config.
    if(clock::now() - mLastSendTime >= std::chrono::milliseconds(SEND_FRAME_INTERVAL_MS))
    {
        GenerateFrame();
        SendFrame();
    }
}

void Transmitter::PrepareStickOutput()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mOutputAxes[JOYSTICK_L] = mJoystick[JOYSTICK_L];
    mOutputAxes[JOYSTICK_R] = mJoystick[JOYSTICK_R];
    if(mCfg.gamepadCfg.swapJoysticks) std::swap(mOutputAxes[0], mOutputAxes[1]);
    if(mCfg.gamepadCfg.invertY) mOutputAxes[0].y = -mOutputAxes[0].y;
    if(mCfg.gamepadCfg.invertCppY) mOutputAxes[1].y = -mOutputAxes[1].y;
    for(int i = 0; i < MAX_JOYSTICK_INDEX; ++i)
    {
        float& x=mOutputAxes[i].x; float& y=mOutputAxes[i].y;
        x = std::isfinite(x) ? std::max(-1.0f, std::min(1.0f, x)) : 0;
        y = std::isfinite(y) ? std::max(-1.0f, std::min(1.0f, y)) : 0;
        if(std::fabs(x) < mCfg.gamepadCfg.deadZone[i]) x = 0;
        if(std::fabs(y) < mCfg.gamepadCfg.deadZone[i]) y = 0;
    }
    int mode=mCfg.gamepadCfg.rightStickMode;
    const AxisValue right=mOutputAxes[1];
    int x=right.x > 0.5f ? 1 : right.x < -0.5f ? -1 : 0;
    int y=right.y > 0.5f ? 1 : right.y < -0.5f ? -1 : 0;
    mSyntheticOutputs=0;
    auto press=[this](int i) { mSyntheticOutputs |= 1u << i; };
    if(mode == 1)
    {
        if(x) press(x > 0 ? N3DS_KEY_INDEX_RIGHT : N3DS_KEY_INDEX_LEFT);
        if(y) press(y > 0 ? N3DS_KEY_INDEX_UP : N3DS_KEY_INDEX_DOWN);
    }
    else if(mode == 2)
    {
        if(x) press(x > 0 ? N3DS_KEY_INDEX_A : N3DS_KEY_INDEX_Y);
        if(y) press(y > 0 ? N3DS_KEY_INDEX_X : N3DS_KEY_INDEX_B);
    }
    else if(mode == 3 && (x || y))
    {
        press(N3DS_KEY_INDEX_A);
        if(x) mOutputAxes[0].x = 1.2f*x;
        if(y) mOutputAxes[0].y = 1.2f*y;
    }
    if(mCfg.gamepadCfg.disableCStick || mode != 0) mOutputAxes[1] = {0,0};
    mOutputStickRange=STICK_RANGE_FULL*mCfg.gamepadCfg.stickRangePercentTenths/RANGE_PERCENT_SCALE;
    mOutputCppRange=CPP_RANGE_FULL*mCfg.gamepadCfg.cppRangePercentTenths/RANGE_PERCENT_SCALE;
}

void Transmitter::MotionEventToFrameData()
{
    float lx=mOutputAxes[0].x, ly=mOutputAxes[0].y;
    float rx=mOutputAxes[1].x, ry=mOutputAxes[1].y;
    auto clamp=[](int v,int hi) { return static_cast<u32>(std::max(0,std::min(hi,v))); };
    if(lx != 0 || ly != 0)
    {
        u32 x=clamp(static_cast<int>(lx*mOutputStickRange+CIRCLE_PAD_CENTER),CIRCLE_PAD_MAX);
        u32 y=clamp(static_cast<int>(ly*mOutputStickRange+CIRCLE_PAD_CENTER),CIRCLE_PAD_MAX);
        mFrameData.circlePadState=(y<<12)|x;
    }
    if(rx != 0 || ry != 0 || mFrameData.irButtonsState != 0)
    {
        u32 x=clamp(static_cast<int>(M_SQRT1_2*(rx+ry)*mOutputCppRange+CPP_CENTER),CPP_MAX);
        u32 y=clamp(static_cast<int>(M_SQRT1_2*(ry-rx)*mOutputCppRange+CPP_CENTER),CPP_MAX);
        mFrameData.cppState=(y<<24)|(x<<16)|(mFrameData.irButtonsState<<8)|CPP_MAGIC;
    }
}

Transmitter::RetVal Transmitter::GetCfgIP(char *buffer, size_t size)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(nullptr == buffer || size == 0)
    {
        ALOGE("buffer is nullptr or size is 0");
        return NOK;
    }
    size_t len = strlen(mCfg.ip);
    if(len >= size)
    {
        ALOGE("Buffer too small: need %zu, got %zu", len + 1, size);
        return NOK;
    }
    memcpy(buffer, mCfg.ip, len + 1);
    return OK;
}

void Transmitter::SetCfgIP(const char* ip)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    strncpy(mCfg.ip, ip ? ip : "", CONFIG_IP_MAX_LEN - 1);
    mCfg.ip[CONFIG_IP_MAX_LEN - 1] = '\0';
}

void Transmitter::SetLocalInterfaces(const std::vector<std::string>& names)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if (mLocalInterfaces != names) {
        mLocalInterfaces = names;
        ++mLocalInterfacesVersion;
    }
}


void Transmitter::SetQuickSwap(INPUT_KEY_INDEX firstInput, INPUT_KEY_INDEX secondInput,
                               N3DS_KEY_INDEX firstOutput, N3DS_KEY_INDEX secondOutput,
                               bool enabled)
{
    if(mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_CUSTOM) {
        for(int i=0;i<MAX_INPUT_KEY_INDEX;++i) {
            if(i == firstInput || i == secondInput || isProtectedInput(i)) continue;
            auto& target=mCfg.gamepadCfg.targetKeyIndex[i];
            if(target == firstOutput || target == secondOutput)
                target=N3DS_KEY_INDEX_INVALID;
        }
        mDisabledOutputs[firstOutput]=false;
        mDisabledOutputs[secondOutput]=false;
    }
    mCfg.gamepadCfg.targetKeyIndex[firstInput]=enabled ? secondOutput : firstOutput;
    mCfg.gamepadCfg.targetKeyIndex[secondInput]=enabled ? firstOutput : secondOutput;
}

void Transmitter::SetInvertAB(bool flg)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    SetQuickSwap(INPUT_KEY_INDEX_A,INPUT_KEY_INDEX_B,N3DS_KEY_INDEX_A,N3DS_KEY_INDEX_B,flg);
    mCfg.gamepadCfg.invertAB=flg;
}

void Transmitter::SetInvertXY(bool flg)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    SetQuickSwap(INPUT_KEY_INDEX_X,INPUT_KEY_INDEX_Y,N3DS_KEY_INDEX_X,N3DS_KEY_INDEX_Y,flg);
    mCfg.gamepadCfg.invertXY=flg;
}

bool Transmitter::GetInvertAB()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    return mCfg.gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_A] == N3DS_KEY_INDEX_B &&
           mCfg.gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_B] == N3DS_KEY_INDEX_A &&
           (mCfg.gamepadCfg.keyMapMode != KEYMAP_MODE_CUSTOM ||
            (!mDisabledOutputs[N3DS_KEY_INDEX_A] && !mDisabledOutputs[N3DS_KEY_INDEX_B]));
}

bool Transmitter::GetInvertXY()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    return mCfg.gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_X] == N3DS_KEY_INDEX_Y &&
           mCfg.gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_Y] == N3DS_KEY_INDEX_X &&
           (mCfg.gamepadCfg.keyMapMode != KEYMAP_MODE_CUSTOM ||
            (!mDisabledOutputs[N3DS_KEY_INDEX_X] && !mDisabledOutputs[N3DS_KEY_INDEX_Y]));
}

void Transmitter::SetPowerMap(bool flg)
{
    mCfg.gamepadCfg.mapPower = flg;
}

bool Transmitter::GetPowerMap()
{
    return mCfg.gamepadCfg.mapPower;
}

void Transmitter::SetPowerOffMap(bool flg)
{
    mCfg.gamepadCfg.mapShut = flg;
}

bool Transmitter::GetPowerOffMap()
{
    return mCfg.gamepadCfg.mapShut;
}

void Transmitter::SetKeyMapMode(int mode)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(mode != KEYMAP_MODE_SIMPLE && mode != KEYMAP_MODE_CUSTOM) return;

    bool wasCustom = (mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_CUSTOM);

    // Leaving custom mode: persist mappings before resetting to defaults
    if(wasCustom && mode == KEYMAP_MODE_SIMPLE)
        SaveConfig();

    mCfg.gamepadCfg.keyMapMode = static_cast<KEYMAP_MODE>(mode);

    if(mode == KEYMAP_MODE_SIMPLE)
    {
        SetDefaultKeyMapValue();
        SetInvertAB(mCfg.gamepadCfg.invertAB);
        SetInvertXY(mCfg.gamepadCfg.invertXY);
    }
    else
    {
        std::string path=gCfgPath+"/config.json";
        int fd=open(path.c_str(),O_RDONLY);
        if(fd >= 0) {
            off_t size=lseek(fd,0,SEEK_END);
            if(size > 0 && size < CONFIG_FILE_MAX_SIZE) {
                lseek(fd,0,SEEK_SET);
                std::string contents(static_cast<size_t>(size),'\0');
                if(read(fd,&contents[0],size) == size) {
                    cJSON* root=cJSON_Parse(contents.c_str());
                    if(root) RestoreKeyMappings(root);
                    cJSON_Delete(root);
                }
            }
            close(fd);
        }
    }
}

int Transmitter::GetKeyMapMode()
{
    return mCfg.gamepadCfg.keyMapMode;
}

void Transmitter::SetSwapJoysticks(bool flg)
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    if(mCfg.gamepadCfg.swapJoysticks == flg) return;
    std::swap(mCfg.gamepadCfg.stickRangePercentTenths,mCfg.gamepadCfg.cppRangePercentTenths);
    mCfg.gamepadCfg.swapJoysticks = flg;
}

bool Transmitter::GetSwapJoysticks()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.swapJoysticks;
}

void Transmitter::SetKeyMapping(int inputIdx, int targetIdx)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(inputIdx < 0 || inputIdx >= MAX_INPUT_KEY_INDEX) return;
    if(targetIdx < 0 || targetIdx >= MAX_N3DS_KEY_INDEX) return;
    mCfg.gamepadCfg.targetKeyIndex[inputIdx] = static_cast<N3DS_KEY_INDEX>(targetIdx);
}

int Transmitter::GetKeyMapping(int inputIdx)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(inputIdx < 0 || inputIdx >= MAX_INPUT_KEY_INDEX) return N3DS_KEY_INDEX_INVALID;
    return static_cast<int>(mCfg.gamepadCfg.targetKeyIndex[inputIdx]);
}

void Transmitter::EnterKeyCapture(int n3dsKeyIndex)
{
    if(n3dsKeyIndex < 0 || n3dsKeyIndex >= MAX_N3DS_KEY_INDEX) return;
    std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);
    mCaptureTargetN3dsKey = static_cast<N3DS_KEY_INDEX>(n3dsKeyIndex);
    mConflictInputIdx = INPUT_KEY_INDEX_INVALID;
    mConflictOldN3dsIdx = N3DS_KEY_INDEX_INVALID;
    mCaptureSessionId++;
}

void Transmitter::ExitKeyCapture()
{
    std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);
    mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
    mConflictInputIdx = INPUT_KEY_INDEX_INVALID;
    mConflictOldN3dsIdx = N3DS_KEY_INDEX_INVALID;
}

int Transmitter::GetCaptureSessionId()
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    return mCaptureSessionId;
}

void Transmitter::ResetKeyMapping()
{
    ExitKeyCapture(); // acquires its own lock
    std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);
    const bool invertAB = mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_SIMPLE && GetInvertAB();
    const bool invertXY = mCfg.gamepadCfg.keyMapMode == KEYMAP_MODE_SIMPLE && GetInvertXY();
    std::fill(std::begin(mDisabledOutputs), std::end(mDisabledOutputs), false);
    SetDefaultKeyMapValue();
    SetInvertAB(invertAB);
    SetInvertXY(invertXY);
    mCfg.gamepadCfg.shutKeys[0] = INPUT_KEY_INDEX_L3;
    mCfg.gamepadCfg.shutKeys[1] = INPUT_KEY_INDEX_R3;
    SaveConfig();
    updateUI();
}

void Transmitter::ResolveKeyConflict(bool accept, int sessionId)
{
    std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);

    if(mCaptureTargetN3dsKey == N3DS_KEY_INDEX_INVALID) return;
    if(mConflictInputIdx == INPUT_KEY_INDEX_INVALID) return;

    // Reject stale resolution requests from dismissed capture sessions
    if(sessionId != 0 && sessionId != mConflictSessionId) return;

    bool special = mConflictOldN3dsIdx == N3DS_KEY_INDEX_POWER
        || mConflictOldN3dsIdx == N3DS_KEY_INDEX_SHUTDOWN;
    if(accept && !special)
    {
        mDisabledOutputs[mCaptureTargetN3dsKey] = false;
        INPUT_KEY_INDEX oldPhysIdx = FindPhysKeyForN3dsKey(mCaptureTargetN3dsKey,
                                                            mConflictInputIdx);

        // Swap: new physical key → capture target
        mCfg.gamepadCfg.targetKeyIndex[mConflictInputIdx] = mCaptureTargetN3dsKey;
        // Reassign the displaced physical key to the old target
        if(oldPhysIdx != INPUT_KEY_INDEX_INVALID)
            mCfg.gamepadCfg.targetKeyIndex[oldPhysIdx] = mConflictOldN3dsIdx;

        SaveConfig();
    }
    // Exit capture mode in both cases
    mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
    mConflictInputIdx = INPUT_KEY_INDEX_INVALID;
    mConflictOldN3dsIdx = N3DS_KEY_INDEX_INVALID;
}

void Transmitter::SetRightStickMode(int mode)
{
    if(mode < 0 || mode > 3) return;
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mCfg.gamepadCfg.rightStickMode = mode;
}
int Transmitter::GetRightStickMode()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.rightStickMode;
}
void Transmitter::SetDisableCStick(bool disabled)
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mCfg.gamepadCfg.disableCStick = disabled;
}
bool Transmitter::GetDisableCStick()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.disableCStick || mCfg.gamepadCfg.rightStickMode != 0;
}
void Transmitter::SetInvertY(bool value)
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mCfg.gamepadCfg.invertY = value;
}
bool Transmitter::GetInvertY()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.invertY;
}
void Transmitter::SetInvertCppY(bool value)
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mCfg.gamepadCfg.invertCppY = value;
}
bool Transmitter::GetInvertCppY()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.invertCppY;
}
void Transmitter::SetStickRangePercent(int tenths)
{
    if(tenths < RANGE_PERCENT_MIN || tenths > RANGE_PERCENT_SCALE) return;
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mCfg.gamepadCfg.stickRangePercentTenths=tenths;
}
int Transmitter::GetStickRangePercent()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.stickRangePercentTenths;
}
void Transmitter::SetCppRangePercent(int tenths)
{
    if(tenths < RANGE_PERCENT_MIN || tenths > RANGE_PERCENT_SCALE) return;
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    mCfg.gamepadCfg.cppRangePercentTenths=tenths;
}
int Transmitter::GetCppRangePercent()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return mCfg.gamepadCfg.cppRangePercentTenths;
}
void Transmitter::SetStickRange(int range)
{
    if(range < 0) return;
    SetStickRangePercent(percentFromLegacyRange(range,STICK_RANGE_FULL));
}
int Transmitter::GetStickRange()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return STICK_RANGE_FULL*mCfg.gamepadCfg.stickRangePercentTenths/RANGE_PERCENT_SCALE;
}
void Transmitter::SetCppRange(int range)
{
    if(range < 0) return;
    SetCppRangePercent(percentFromLegacyRange(range,CPP_RANGE_FULL));
}
int Transmitter::GetCppRange()
{
    std::lock_guard<std::mutex> lock(mInputOptionsMutex);
    return CPP_RANGE_FULL*mCfg.gamepadCfg.cppRangePercentTenths/RANGE_PERCENT_SCALE;
}

void Transmitter::ApplyDisabledMappings()
{
    if(mCfg.gamepadCfg.keyMapMode != KEYMAP_MODE_CUSTOM) return;
    for(int i = 0; i < MAX_INPUT_KEY_INDEX; ++i)
    {
        int out = mCfg.gamepadCfg.targetKeyIndex[i];
        if(out >= 0 && out < MAX_N3DS_KEY_INDEX && !isProtectedOutput(out) && mDisabledOutputs[out])
            mCfg.gamepadCfg.targetKeyIndex[i] = N3DS_KEY_INDEX_INVALID;
    }
}

void Transmitter::SelectKeyMapping(int targetIndex, int physicalIndex)
{
    std::lock_guard<std::recursive_mutex> stateLock(mCaptureMutex);
    if(targetIndex < 0 || targetIndex >= MAX_N3DS_KEY_INDEX ||
       targetIndex == N3DS_KEY_INDEX_POWER ||
       targetIndex == N3DS_KEY_INDEX_SHUTDOWN || physicalIndex < -1 || physicalIndex >= MAX_INPUT_KEY_INDEX)
        return;
    if(mCfg.gamepadCfg.keyMapMode != KEYMAP_MODE_CUSTOM) return;
    EnterKeyCapture(targetIndex);
    if(physicalIndex == -1)
    {
        std::lock_guard<std::recursive_mutex> lock(mCaptureMutex);
        mDisabledOutputs[targetIndex] = true;
        ApplyDisabledMappings();
        mCaptureTargetN3dsKey = N3DS_KEY_INDEX_INVALID;
        SaveConfig();
        callOnCaptureResult(gN3DsKeyTab[targetIndex].name, "None", false, nullptr);
        return;
    }
    GameActivityKeyEvent event = {};
    event.action = AKEY_EVENT_ACTION_DOWN;
    ProcessKeyCapture(&event, static_cast<INPUT_KEY_INDEX>(physicalIndex));
}

void Transmitter::UpdateInputMonitor()
{
    std::string held, sent;
    auto append=[](std::string& to,const char* name) { if(!to.empty()) to += ", "; to += name; };
    for(int i = 0; i < MAX_INPUT_KEY_INDEX; ++i)
    {
        bool down=mRawHeld[i];
        if(down) append(held,gInputKeyTab[i].name);
    }
    for(int i=0;i<MAX_N3DS_KEY_INDEX;++i)
    {
        const auto& key=gN3DsKeyTab[i];
        bool down=key.obj == FIRST ? !(mFrameData.hidPad & (1u<<key.offset)) :
                  key.obj == FOURTH ? !!(mFrameData.irButtonsState & (1u<<key.offset)) :
                  key.obj == FIFTH ? !!(mFrameData.interfaceButtons & (1u<<key.offset)) : false;
        if(down) append(sent,key.name);
    }
    std::lock_guard<std::mutex> lock(mMonitorMutex);
    mMonitorState.lastButton=mLastButtonEvent;
    mMonitorState.lastAxis=mLastAxisEvent;
    mMonitorState.held=held.empty()?"-":std::move(held);
    mMonitorState.sent=sent.empty()?"-":std::move(sent);
    mMonitorState.axes[0]=mOutputAxes[0];
    mMonitorState.axes[1]=mOutputAxes[1];
}
std::string Transmitter::GetInputMonitor()
{
    InputMonitorState state;
    {
        std::lock_guard<std::mutex> lock(mMonitorMutex);
        state=mMonitorState;
    }
    cJSON* root=cJSON_CreateObject();
    cJSON_AddStringToObject(root,"lastButton",state.lastButton.c_str());
    cJSON_AddStringToObject(root,"lastAxis",state.lastAxis.c_str());
    cJSON_AddStringToObject(root,"held",state.held.c_str());
    cJSON_AddStringToObject(root,"sent",state.sent.c_str());
    cJSON_AddNumberToObject(root,"leftX",state.axes[0].x);
    cJSON_AddNumberToObject(root,"leftY",state.axes[0].y);
    cJSON_AddNumberToObject(root,"rightX",state.axes[1].x);
    cJSON_AddNumberToObject(root,"rightY",state.axes[1].y);
    char* json=cJSON_PrintUnformatted(root);
    std::string result=json?json:"{}";
    cJSON_free(json);
    cJSON_Delete(root);
    return result;
}

void Transmitter::RestoreKeyMappings(cJSON* root)
{
    const cJSON* disabled=cJSON_GetObjectItem(root,"disabledOutputs");
    for(int i=0;i<MAX_N3DS_KEY_INDEX;++i) {
        const cJSON* value=cJSON_GetObjectItem(disabled,gN3DsKeyTab[i].name);
        if(cJSON_IsBool(value) && !isProtectedOutput(i)) mDisabledOutputs[i]=cJSON_IsTrue(value);
    }
    auto mappings=canonicalMappings(root);
    for(int out=0;out<MAX_N3DS_KEY_INDEX;++out) {
        if(isProtectedOutput(out) || mappings[out] == -2) continue;
        for(int in=0;in<MAX_INPUT_KEY_INDEX;++in)
            if(mCfg.gamepadCfg.targetKeyIndex[in] == out)
                mCfg.gamepadCfg.targetKeyIndex[in]=N3DS_KEY_INDEX_INVALID;
    }
    for(int out=0;out<MAX_N3DS_KEY_INDEX;++out)
        if(!isProtectedOutput(out) && mappings[out] >= 0 && mappings[out] < MAX_INPUT_KEY_INDEX)
            mCfg.gamepadCfg.targetKeyIndex[mappings[out]]=static_cast<N3DS_KEY_INDEX>(out);
    mCfg.gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_SHARE]=N3DS_KEY_INDEX_POWER;
    mCfg.gamepadCfg.targetKeyIndex[INPUT_KEY_INDEX_SCRSHOT]=N3DS_KEY_INDEX_POWER;
    ApplyDisabledMappings();
}
