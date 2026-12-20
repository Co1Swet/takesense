#pragma once
#include <Intro/Intros.hpp>

class VirtualUser final :public CSModule<VirtualUser> {
    TKSReflBool(enabled, true);

    bool Init()override;
    void Main();
    void ProcessMsg(tks::Message& Msg)override;
};