#pragma once

#include "quasilab/graph/Graph.h"

#include <QDockWidget>
#include <map>
#include <vector>

class QTreeWidget;
class QTreeWidgetItem;

namespace QuasiLab::UI {

class PartitionDock : public QDockWidget {
    Q_OBJECT

public:
    explicit PartitionDock(QWidget* parent = nullptr);
    ~PartitionDock() override = default;

    // Updates view with 1-WL vertex partition
    void displayVertexPartition(const std::vector<Graph::ColorId>& colors);

    // Updates view with 2-WL pair and edge relations
    void displayTwoWLPartition(const std::vector<Graph::ColorId>& diagColors,
                               const std::vector<Graph::Edge>& edges,
                               const std::vector<Graph::ColorId>& edgeColors,
                               std::size_t totalRelations);

    void clear();

signals:
    void vertexClassSelected(Graph::ColorId classId);
    void edgeRelationSelected(Graph::ColorId relationId);
    void highlightCleared();

private slots:
    void onItemClicked(QTreeWidgetItem* item, int column);

private:
    void setupTree();

    QTreeWidget* m_tree{nullptr};
};

} // namespace QuasiLab::UI