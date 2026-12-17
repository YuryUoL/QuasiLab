#pragma once

#include "quasilab/graph/Graph.h"
#include <string>
#include <filesystem>

namespace QuasiLab::IO {

class GraphJson {
public:
    // Saves a graph to a simple JSON format
    static bool saveToFile(const Graph::Graph& graph, const std::filesystem::path& path, std::string* errorMsg = nullptr);

    // Loads a graph from a JSON file
    static std::optional<Graph::Graph> loadFromFile(const std::filesystem::path& path, std::string* errorMsg = nullptr);

    // Serializes graph to a JSON string
    static std::string serialize(const Graph::Graph& graph);

    // Deserializes graph from a JSON string
    static std::optional<Graph::Graph> deserialize(const std::string& jsonStr, std::string* errorMsg = nullptr);
};

} // namespace QuasiLab::IO