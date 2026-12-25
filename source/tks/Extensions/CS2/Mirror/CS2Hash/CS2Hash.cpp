#include "CS2Hash.hpp"
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <format>

uint32_t CS2Hash::WrapHash(const std::string& str) {
    return this->CSHashString(str.c_str(), str.length(), str.length() ^ 0x31415926);
}

bool CS2Hash::Init() {
    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](tks::Message& msg) {
        ins->OnClient();
        });

    return true;
}
void CS2Hash::OnClient() {
    auto pattern = CS2::Signatures::Utils::CSHashString;

    this->CSHashString = (HashFunc_t)this->CS2->client.GetTextRegion()
        .FindRegion(pattern).Data();

    for (std::size_t i = 0; i < sizeof(CS2::GameEventKey::kKeyNames) /
        sizeof(CS2::GameEventKey::kKeyNames[0]); ++i) {
        const auto key = std::string(CS2::GameEventKey::kKeyNames[i]);
        const auto calculatedHash = ins->WrapHash(key);
        const auto precomputedHash = CS2::GameEventKey::kKeys[i].hash;
        if (calculatedHash != precomputedHash) {
            tks::ErrorTerminate(std::format(
                "CS2哈希校验失败：{}，预计算值：{}，实时计算值：{}",
                key, precomputedHash, calculatedHash));
        }
    }

    this->LogSucc("CS2预计算哈希与实时计算哈希全部一致");
}