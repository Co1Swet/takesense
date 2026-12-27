#include "AudioClock.hpp"
#include "AudioTypes.hpp"
#include <Windows.h>
#include <cmath>

av::Timestamp tks::NowQpc() {
    LARGE_INTEGER counter{};
    LARGE_INTEGER frequency{};
    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);
    if (frequency.QuadPart <= 0) {
        return {};
    }
    const long double seconds =
        static_cast<long double>(counter.QuadPart) / static_cast<long double>(frequency.QuadPart);
    const auto ticks = static_cast<int64_t>(std::llround(seconds * 10'000'000.0L));
    return av::Timestamp(ticks, QpcTimeBase);
}
