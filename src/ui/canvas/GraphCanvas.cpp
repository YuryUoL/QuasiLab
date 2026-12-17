#include "quasilab/ui/canvas/GraphCanvas.h"
#include "quasilab/ui/canvas/GraphItems.h"

#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPen>
#include <QBrush>
#include <cmath>
#include <numbers>

namespace QuasiLab::UI {

static const std::vector<QColor> Palette = {
    QColor(70, 130, 180),  // SteelBlue (class 0)
    QColor(220, 80, 80),   // Crimson (class 1)
    QColor(60, 179, 113),  // MediumSeaGreen (class 2)
    QColor(238, 153, 34),  // DarkOrange (class 3)
    QColor(147, 112, 219), // MediumPurple (class 4)
    QColor(218, 112, 214), // Orchid (class 5)
    QColor(72, 209, 204),  // Turquoise (class 6)
    QColor(188, 143, 143)  // RosyBrown (class 7)
};

GraphCanvas::GraphCanvas(QWidget* parent)
    : QGraphicsView(parent)
{
    setObjectName("GraphCanvas");
    m_scene = new QGraphicsScene(this);
    m_scene->setObjectName("GraphScene");
    m_scene->setSceneRect(-1000, -1000, 2000, 2000);

    setScene(m_scene);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);

    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorUnderMouse);

    setDragMode(QGraphicsView::RubberBandDrag);

    connect(m_scene, &QGraphicsScene::selectionChanged,
            this, &GraphCanvas::onSceneSelectionChanged);
}

void GraphCanvas::clearCanvas()
{
    m_scene->clear();
    m_vertexItems.clear();
    m_edgeItems.clear();
    resetZoom();
    emit selectionCleared();
}

void GraphCanvas::renderGraph(const Graph::Graph& graph)
{
    m_scene->clear();
    m_vertexItems.clear();
    m_edgeItems.clear();
    resetTransform();
    m_currentZoom = 1.0;

    const std::size_t n = graph.numVertices();
    if (n == 0) {
        emit selectionCleared();
        return;
    }

    constexpr double radius = 190.0;
    constexpr double vertexRadius = 18.0;

    m_vertexItems.resize(n, nullptr);
    QPen vertexBorder(QColor(30, 45, 60), 2.0);

    // 1. Create Draggable Vertices
    for (std::size_t i = 0; i < n; ++i) {
        double angle = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n) - (std::numbers::pi / 2.0);
        QPointF pos(radius * std::cos(angle), radius * std::sin(angle));

        auto* vItem = new VertexItem(static_cast<Graph::VertexId>(i), vertexRadius);
        vItem->setPos(pos);
        vItem->setPen(vertexBorder);

        Graph::ColorId col = graph.color(static_cast<Graph::VertexId>(i));
        vItem->setBrush(QBrush(Palette[col % Palette.size()]));

        // Label child item
        auto* text = new QGraphicsSimpleTextItem(QString::number(i), vItem);
        text->setBrush(Qt::white);
        QFont f = text->font();
        f.setBold(true);
        f.setPointSize(10);
        text->setFont(f);
        QRectF bounds = text->boundingRect();
        text->setPos(-bounds.width() / 2.0, -bounds.height() / 2.0);

        m_scene->addItem(vItem);
        m_vertexItems[i] = vItem;
    }

    // 2. Create Dynamic Edges in the EXACT sequence of graph.edges()
    auto edges = graph.edges();
    m_edgeItems.reserve(edges.size());
    for (const auto& edge : edges) {
        if (edge.u < n && edge.v < n) {
            auto* eItem = new EdgeItem(m_vertexItems[edge.u], m_vertexItems[edge.v]);
            m_scene->addItem(eItem);
            m_edgeItems.push_back(eItem);
        }
    }

    emit selectionCleared();
    fitGraphInView();
}

void GraphCanvas::updateColors(const std::vector<Graph::ColorId>& colors)
{
    for (std::size_t i = 0; i < m_vertexItems.size() && i < colors.size(); ++i) {
        if (m_vertexItems[i]) {
            QColor brushColor = Palette[colors[i] % Palette.size()];
            m_vertexItems[i]->setBrush(QBrush(brushColor));
        }
    }
}

void GraphCanvas::updateEdgeColors(const std::vector<Graph::ColorId>& edgeColors)
{
    for (std::size_t i = 0; i < m_edgeItems.size() && i < edgeColors.size(); ++i) {
        if (m_edgeItems[i]) {
            QColor col = Palette[edgeColors[i] % Palette.size()];
            QPen pen(col, 3.5);
            pen.setCapStyle(Qt::RoundCap);
            m_edgeItems[i]->setPen(pen);
        }
    }
}

void GraphCanvas::resetEdgeColors()
{
    QPen defaultPen(QColor(120, 140, 160), 2.5);
    defaultPen.setCapStyle(Qt::RoundCap);
    for (auto* eItem : m_edgeItems) {
        if (eItem) {
            eItem->setPen(defaultPen);
        }
    }
}

void GraphCanvas::applyZoom(double factor)
{
    constexpr double minZoom = 0.05;
    constexpr double maxZoom = 25.0;

    double newZoom = m_currentZoom * factor;
    if (newZoom < minZoom || newZoom > maxZoom) {
        return;
    }

    m_currentZoom = newZoom;
    scale(factor, factor);
}

void GraphCanvas::zoomIn()
{
    applyZoom(1.2);
}

void GraphCanvas::zoomOut()
{
    applyZoom(1.0 / 1.2);
}

void GraphCanvas::resetZoom()
{
    resetTransform();
    m_currentZoom = 1.0;
}

void GraphCanvas::fitGraphInView()
{
    if (!m_scene->items().isEmpty()) {
        fitInView(m_scene->itemsBoundingRect().adjusted(-30, -30, 30, 30), Qt::KeepAspectRatio);
        m_currentZoom = transform().m11();
    }
}

void GraphCanvas::wheelEvent(QWheelEvent* event)
{
    constexpr double factor = 1.15;
    if (event->angleDelta().y() > 0) {
        applyZoom(factor);
    } else if (event->angleDelta().y() < 0) {
        applyZoom(1.0 / factor);
    }
    event->accept();
}

void GraphCanvas::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            zoomIn();
            event->accept();
            break;
        case Qt::Key_Minus:
        case Qt::Key_Underscore:
            zoomOut();
            event->accept();
            break;
        case Qt::Key_0:
            resetZoom();
            event->accept();
            break;
        case Qt::Key_F:
            fitGraphInView();
            event->accept();
            break;
        default:
            QGraphicsView::keyPressEvent(event);
            break;
    }
}

void GraphCanvas::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton ||
       (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ControlModifier))) {
        setDragMode(QGraphicsView::ScrollHandDrag);

        QMouseEvent panEvent(
            event->type(),
            event->position(),
            event->globalPosition(),
            Qt::LeftButton,
            Qt::LeftButton,
            event->modifiers(),
            event->pointingDevice()
        );
        QGraphicsView::mousePressEvent(&panEvent);
        return;
    }

    QGraphicsView::mousePressEvent(event);
}

void GraphCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (dragMode() == QGraphicsView::ScrollHandDrag) {
        QMouseEvent panReleaseEvent(
            event->type(),
            event->position(),
            event->globalPosition(),
            Qt::LeftButton,
            Qt::NoButton,
            event->modifiers(),
            event->pointingDevice()
        );
        QGraphicsView::mouseReleaseEvent(&panReleaseEvent);
        setDragMode(QGraphicsView::RubberBandDrag);
        return;
    }

    QGraphicsView::mouseReleaseEvent(event);
}

void GraphCanvas::onSceneSelectionChanged()
{
    QList<QGraphicsItem*> selected = m_scene->selectedItems();
    if (selected.isEmpty()) {
        emit selectionCleared();
        return;
    }

    for (auto* item : selected) {
        auto* vItem = dynamic_cast<VertexItem*>(item);
        if (vItem) {
            emit vertexSelected(vItem->vertexId());
            return;
        }
    }
}

} // namespace QuasiLab::UI