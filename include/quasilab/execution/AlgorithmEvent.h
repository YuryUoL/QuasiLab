#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace QuasiLab::Execution {

enum class EventType {
    Started,
    Stepped,
    Converged,
    Reset,
    Message
};

struct AlgorithmEvent {
    EventType type{EventType::Message};
    std::size_t stepIndex{0};
    std::string description;
    std::size_t numClasses{0};
    bool isStable{false};
};

} // namespace QuasiLab::Execution