add_library(MediaSystem
    MediaSystem.cpp

    Audio/IAudioSource.hpp
    Audio/AudioTypes.hpp
    Audio/AudioClock.hpp
    Audio/AudioClock.cpp
    Audio/AudioStreamConverter.hpp
    Audio/AudioStreamConverter.cpp
    Audio/AudioTimeline.hpp
    Audio/AudioTimeline.cpp
    Audio/AudioEncoding.hpp
    Audio/AudioEncoding.cpp
    Audio/AudioSourceManager.hpp
    Audio/AudioSourceManager.cpp

    AVCodecManager/AVCodecManager.cpp
    AVCodecManager/OpenH264/OpenH264.cpp
    AVCodecManager/H264Nvenc/H264Nvenc.cpp
    AVCodecManager/H264Mf/H264Mf.cpp

    MediaProcesser/MediaProcesser.cpp
    MediaProcesser/AudioModify/AudioModify.cpp
)
add_subdirectory(MediaRecorder)
target_link_libraries(MediaSystem PUBLIC
    MediaRecorder
)
