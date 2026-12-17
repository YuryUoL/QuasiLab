#pragma once

#include "quasilab/graph/Graph.h"

#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <vector>

namespace QuasiLab::UI {

class EdgeItem;

class VertexItem : public QGraphicsEllipseItem {
public:
    VertexItem(Graph::VertexId id, qreal radius, QGraphicsItem* parent = nullptr);

    [[nodiscard]] Graph::VertexId vertexId() const noexcept { return m_id; }
    void addEdge(EdgeItem* edge);

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

private:
    Graph::VertexId m_id;
    std::vector<EdgeItem*> m_edges;
};

class EdgeItem : public QGraphicsLineItem {
public:
    EdgeItem(VertexItem* source, VertexItem* dest, QGraphicsItem* parent = nullptr);

    void adjust();
    [[nodiscard]] VertexItem* source() const noexcept { return m_source; }
    [[nodiscard]] VertexItem* dest() const noexcept { return m_dest; }

private:
    VertexItem* m_source;
    VertexItem* m_dest;
};

} // namespace QuasiLab::UI