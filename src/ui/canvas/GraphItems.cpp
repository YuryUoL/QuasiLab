#include "quasilab/ui/canvas/GraphItems.h"

#include <QPen>
#include <QBrush>

namespace QuasiLab::UI {

// --- VertexItem ---

VertexItem::VertexItem(Graph::VertexId id, qreal radius, QGraphicsItem* parent)
    : QGraphicsEllipseItem(-radius, -radius, radius * 2.0, radius * 2.0, parent)
    , m_id(id)
{
    setFlags(QGraphicsItem::ItemIsSelectable |
             QGraphicsItem::ItemIsMovable |
             QGraphicsItem::ItemSendsGeometryChanges);
    setData(0, static_cast<uint>(id));
    setZValue(2); // Render vertices above edges
}

void VertexItem::addEdge(EdgeItem* edge)
{
    m_edges.push_back(edge);
}

QVariant VertexItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged) {
        // As the vertex is dragged, update all connected edges dynamically
        for (auto* edge : m_edges) {
            edge->adjust();
        }
    }
    return QGraphicsEllipseItem::itemChange(change, value);
}

// --- EdgeItem ---

EdgeItem::EdgeItem(VertexItem* source, VertexItem* dest, QGraphicsItem* parent)
    : QGraphicsLineItem(parent)
    , m_source(source)
    , m_dest(dest)
{
    setZValue(1); // Render edges below vertices
    QPen pen(QColor(120, 140, 160), 2.5);
    pen.setCapStyle(Qt::RoundCap);
    setPen(pen);

    m_source->addEdge(this);
    m_dest->addEdge(this);
    adjust();
}

void EdgeItem::adjust()
{
    if (!m_source || !m_dest) return;
    setLine(QLineF(m_source->pos(), m_dest->pos()));
}

} // namespace QuasiLab::UI