#include "mod/MyMod.h"
#include <ll/api/mod/RegisterHelper.h>
#include <windows.h>
#include <mmsystem.h>
#include <filesystem>

namespace my_mod {

MyMod& MyMod::getInstance() {
    static MyMod instance;
    return instance;
}

bool MyMod::load() {
    auto soundPath = getSelf().getModDir() / "mojang.wav";
    if (std::filesystem::exists(soundPath)) {
        PlaySoundW(soundPath.c_str(), nullptr, SND_FILENAME | SND_ASYNC);
    }
    return true;
}

bool MyMod::enable() { return true; }
bool MyMod::disable() { return true; }

} // namespace my_mod

LL_REGISTER_MOD(my_mod::MyMod, my_mod::MyMod::getInstance());
