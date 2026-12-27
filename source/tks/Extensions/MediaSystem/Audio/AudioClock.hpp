#pragma once
#include <avcpp/timestamp.h>

namespace tks {
    // 读取 QueryPerformanceCounter，并转换成与 WASAPI pu64QPCPosition 相同的时间基（100ns）。
    av::Timestamp NowQpc();
}
