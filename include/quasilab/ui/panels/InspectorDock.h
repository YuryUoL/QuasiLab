#pragma once

#include "quasilab/graph/Graph.h"

#include <QDockWidget>
#include <optional>

class QTableWidget;

namespace QuasiLab::UI {

class InspectorDock : public QDockWidget {
    Q_OBJECT

public:
    explicit InspectorDock(QWidget* parent = nullptr);
    ~InspectorDock() override = default;

    void inspectVertex(Graph::VertexId v, const Graph::Graph& graph,
                       std::optional<Graph::ColorId> displayedClass = std::nullopt);
    void clear();

private:
    void setupTable();
    void addRow(const QString& key, const QString& val);

    QTableWidget* m_table{nullptr};
};

} // namespace QuasiLab::UI