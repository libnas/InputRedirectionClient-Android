//
// Created by 荆荣 on 2025/8/8.
//

#ifndef IRCA_CONFIG_H
#define IRCA_CONFIG_H
#include "Gamepad.h"

#define CONFIG_IP_MAX_LEN 64
#define CONFIG_JSON_VERSION 2


typedef enum KEYMAP_MODE
{
    KEYMAP_MODE_SIMPLE = 0,
    KEYMAP_MODE_CUSTOM
}KEYMAP_MODE;

/* NOTE: REMEMBER to set default value in
 * Transmitter::SetDefaultConfigValue
 * */
typedef struct GamepadCfg
{
    float deadZone[MAX_JOYSTICK_INDEX];
    KEYMAP_MODE keyMapMode;
    bool swapJoysticks;
    int rightStickMode; // 0=off, 1=D-pad, 2=ABXY, 3=Smash
    bool disableCStick; // manual preference, conversion always disables C-Stick
    bool invertY;
    bool invertCppY;
    int stickRangePercentTenths;
    int cppRangePercentTenths;
    bool invertAB;
    bool invertXY;
    bool mapHome;
    bool mapPower;
    bool mapShut;
    N3DS_KEY_INDEX  targetKeyIndex[MAX_INPUT_KEY_INDEX];
    INPUT_KEY_INDEX shutKeys[2];  // SHUTDOWN combo
}GamepadCfg;

typedef struct Config
{
    char ip[CONFIG_IP_MAX_LEN];
    GamepadCfg gamepadCfg;
}Config;

#endif //IRCA_CONFIG_H