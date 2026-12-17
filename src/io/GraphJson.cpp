#include "quasilab/io/GraphJson.h"

#include <fstream>
#include <sstream>
#include <format>
#include <regex>

namespace QuasiLab::IO {

std::string GraphJson::serialize(const Graph::Graph& graph)
{
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"vertices\": " << graph.numVertices() << ",\n";
    oss << "  \"edges\": [\n";

    auto edges = graph.edges();
    for (std::size_t i = 0; i < edges.size(); ++i) {
        oss << "    [" << edges[i].u << ", " << edges[i].v << "]";
        if (i + 1 < edges.size()) oss << ",";
        oss << "\n";
    }
    oss << "  ],\n";

    oss << "  \"colors\": [";
    for (std::size_t i = 0; i < graph.numVertices(); ++i) {
        oss << graph.color(static_cast<Graph::VertexId>(i));
        if (i + 1 < graph.numVertices()) oss << ", ";
    }
    oss << "]\n";
    oss << "}\n";

    return oss.str();
}

bool GraphJson::saveToFile(const Graph::Graph& graph, const std::filesystem::path& path, std::string* errorMsg)
{
    std::ofstream out(path);
    if (!out.is_open()) {
        if (errorMsg) *errorMsg = std::format("Could not open file for writing: {}", path.string());
        return false;
    }

    out << serialize(graph);
    return true;
}

std::optional<Graph::Graph> GraphJson::deserialize(const std::string& jsonStr, std::string* errorMsg)
{
    try {
        // Extract vertices: "vertices": \s* (\d+)
        std::regex vertRegex(R"("vertices"\s*:\s*(\d+))");
        std::smatch vertMatch;
        if (!std::regex_search(jsonStr, vertMatch, vertRegex)) {
            if (errorMsg) *errorMsg = "Missing 'vertices' integer field in JSON.";
            return std::nullopt;
        }

        std::size_t numVerts = std::stoul(vertMatch[1].str());
        Graph::Graph g(numVerts);

        // Extract edges: \[ \s* (\d+) \s* , \s* (\d+) \s* \]
        std::regex edgeRegex(R"(\[\s*(\d+)\s*,\s*(\d+)\s*\])");
        auto edgeBegin = std::sregex_iterator(jsonStr.begin(), jsonStr.end(), edgeRegex);
        auto edgeEnd = std::sregex_iterator();

        for (auto it = edgeBegin; it != edgeEnd; ++it) {
            std::size_t u = std::stoul((*it)[1].str());
            std::size_t v = std::stoul((*it)[2].str());
            if (u < numVerts && v < numVerts) {
                g.addEdge(static_cast<Graph::VertexId>(u), static_cast<Graph::VertexId>(v));
            }
        }

        // Extract colors if present
        std::regex colorsArrayRegex(R"("colors"\s*:\s*\[([^\]]*)\])");
        std::smatch colorsMatch;
        if (std::regex_search(jsonStr, colorsMatch, colorsArrayRegex)) {
            std::string colorsContent = colorsMatch[1].str();
            std::regex numRegex(R"(\d+)");
            auto colBegin = std::sregex_iterator(colorsContent.begin(), colorsContent.end(), numRegex);
            auto colEnd = std::sregex_iterator();

            std::size_t idx = 0;
            for (auto it = colBegin; it != colEnd && idx < numVerts; ++it, ++idx) {
                g.setColor(static_cast<Graph::VertexId>(idx), static_cast<Graph::ColorId>(std::stoul(it->str())));
            }
        }

        return g;
    } catch (const std::exception& ex) {
        if (errorMsg) *errorMsg = std::format("JSON Parse Error: {}", ex.what());
        return std::nullopt;
    }
}

std::optional<Graph::Graph> GraphJson::loadFromFile(const std::filesystem::path& path, std::string* errorMsg)
{
    std::ifstream in(path);
    if (!in.is_open()) {
        if (errorMsg) *errorMsg = std::format("Could not open file: {}", path.string());
        return std::nullopt;
    }

    std::stringstream buffer;
    buffer << in.rdbuf();
    return deserialize(buffer.str(), errorMsg);
}

} // namespace QuasiLab::IO