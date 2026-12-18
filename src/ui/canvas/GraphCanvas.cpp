#include "quasilab/ui/canvas/GraphCanvas.h"
#include "quasilab/ui/canvas/GraphItems.h"
#include "quasilab/ui/ColorPalette.h"

#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QLabel>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QEvent>
#include <QPen>
#include <QBrush>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace QuasiLab::UI {

namespace {
const QColor DefaultVertexBorder(30, 45, 60);
const QColor DefaultEdgeColor(120, 140, 160);
} // namespace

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
    setMouseTracking(true);
    viewport()->setMouseTracking(true);

    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorUnderMouse);

    setDragMode(QGraphicsView::RubberBandDrag);

    connect(m_scene, &QGraphicsScene::selectionChanged,
            this, &GraphCanvas::onSceneSelectionChanged);

    m_algebraOverlayLabel = new QLabel(viewport());
    m_algebraOverlayLabel->setObjectName("AlgebraOverlayLabel");
    m_algebraOverlayLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_algebraOverlayLabel->setWordWrap(true);
    m_algebraOverlayLabel->setMaximumWidth(460);
    m_algebraOverlayLabel->setStyleSheet(
        "background-color: rgba(20, 30, 42, 220); color: #eef6ff; "
        "border: 1px solid #5b7a99; border-radius: 4px; padding: 4px 7px; "
        "font-family: Monospace; font-size: 10pt;");
    m_algebraOverlayLabel->hide();
}

void GraphCanvas::clearCanvas()
{
    {
        // Scene item destruction emits selectionChanged while item pointers
        // are being invalidated; defer selection updates until vectors are
        // reset and emit selectionCleared explicitly below.
        QSignalBlocker blocker(m_scene);
        m_scene->clear();
    }
    m_vertexItems.clear();
    m_edgeItems.clear();
    m_vertexDegrees.clear();
    m_vertexColorIds.clear();
    m_edgeColorIds.clear();
    m_hasEdgeColors = false;
    m_highlightKind = HighlightKind::None;
    m_highlightId = 0;
    m_hoveredVertex.reset();
    m_individualizedVertices.clear();
    m_algebraOverlay = GraphAlgebraOverlay{};
    updateAlgebraOverlayLabel();
    resetZoom();
    emit selectionCleared();
}

void GraphCanvas::renderGraph(const Graph::Graph& graph)
{
    {
        // Scene item destruction emits selectionChanged while item pointers
        // are being invalidated; suppress it until the new graph is built and
        // selectionCleared is emitted explicitly.
        QSignalBlocker blocker(m_scene);
        m_scene->clear();
    }
    m_vertexItems.clear();
    m_edgeItems.clear();
    m_vertexDegrees.clear();
    m_vertexColorIds.clear();
    m_edgeColorIds.clear();
    m_hasEdgeColors = false;
    m_highlightKind = HighlightKind::None;
    m_highlightId = 0;
    m_hoveredVertex.reset();
    m_individualizedVertices.clear();
    m_algebraOverlay = GraphAlgebraOverlay{};
    updateAlgebraOverlayLabel();
    resetTransform();
    m_currentZoom = 1.0;

    const std::size_t n = graph.numVertices();
    if (n == 0) {
        emit selectionCleared();
        return;
    }

    m_vertexDegrees.assign(n, 0);
    const auto edges = graph.edges();
    for (const auto& edge : edges) {
        if (edge.u < n && edge.v < n) {
            ++m_vertexDegrees[edge.u];
            if (edge.u != edge.v) {
                ++m_vertexDegrees[edge.v];
            }
        }
    }

    constexpr double layoutRadius = 190.0;

    m_vertexItems.resize(n, nullptr);
    m_vertexColorIds.resize(n, 0);

    // 1. Create Draggable Vertices
    for (std::size_t i = 0; i < n; ++i) {
        const double angle = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n) - (std::numbers::pi / 2.0);
        const QPointF pos(layoutRadius * std::cos(angle), layoutRadius * std::sin(angle));

        const double r = computeVertexRadius(i, m_vertexDegrees[i]);
        auto* vItem = new VertexItem(static_cast<Graph::VertexId>(i), r);
        vItem->setPos(pos);
        vItem->setPen(QPen(DefaultVertexBorder, 2.0));

        const Graph::ColorId col = graph.color(static_cast<Graph::VertexId>(i));
        m_vertexColorIds[i] = col;
        vItem->setBrush(QBrush(classColor(col)));

        // Label child item
        auto* text = new QGraphicsSimpleTextItem(QString::number(i), vItem);
        text->setBrush(Qt::white);
        QFont f = text->font();
        f.setBold(true);
        text->setFont(f);
        updateVertexLabelPosition(text, r);

        m_scene->addItem(vItem);
        m_vertexItems[i] = vItem;
    }

    // 2. Create Dynamic Edges in the EXACT sequence of graph.edges()
    m_edgeItems.reserve(edges.size());
    m_edgeColorIds.assign(edges.size(), 0);
    QPen initialEdgePen(DefaultEdgeColor, m_edgeThickness);
    initialEdgePen.setCapStyle(Qt::RoundCap);

    for (const auto& edge : edges) {
        if (edge.u < n && edge.v < n) {
            auto* eItem = new EdgeItem(m_vertexItems[edge.u], m_vertexItems[edge.v]);
            eItem->setPen(initialEdgePen);
            m_scene->addItem(eItem);
            m_edgeItems.push_back(eItem);
        }
    }

    for (std::size_t i = 0; i < m_vertexItems.size(); ++i)
        updateVertexToolTip(i);
    for (std::size_t i = 0; i < m_edgeItems.size(); ++i)
        updateEdgeToolTip(i);

    emit selectionCleared();
    fitGraphInView();
}

void GraphCanvas::updateColors(const std::vector<Graph::ColorId>& colors)
{
    if (m_vertexColorIds.size() < m_vertexItems.size())
        m_vertexColorIds.resize(m_vertexItems.size(), 0);

    const std::size_t count = std::min(m_vertexItems.size(), colors.size());
    for (std::size_t i = 0; i < count; ++i)
        m_vertexColorIds[i] = colors[i];

    for (std::size_t i = 0; i < m_vertexItems.size(); ++i)
        updateVertexToolTip(i);

    applyHighlightStyling();
}

void GraphCanvas::updateEdgeColors(const std::vector<Graph::ColorId>& edgeColors)
{
    m_edgeColorIds.resize(m_edgeItems.size(), 0);
    const std::size_t count = std::min(m_edgeItems.size(), edgeColors.size());
    for (std::size_t i = 0; i < count; ++i)
        m_edgeColorIds[i] = edgeColors[i];
    m_hasEdgeColors = true;

    for (std::size_t i = 0; i < m_edgeItems.size(); ++i)
        updateEdgeToolTip(i);

    applyHighlightStyling();
}

void GraphCanvas::resetEdgeColors()
{
    m_hasEdgeColors = false;
    for (std::size_t i = 0; i < m_edgeItems.size(); ++i)
        updateEdgeToolTip(i);
    applyHighlightStyling();
}

void GraphCanvas::highlightVertexClass(Graph::ColorId classId)
{
    m_highlightKind = HighlightKind::VertexClass;
    m_highlightId = classId;
    applyHighlightStyling();
}

void GraphCanvas::highlightEdgeRelation(Graph::ColorId relationId)
{
    m_highlightKind = HighlightKind::EdgeRelation;
    m_highlightId = relationId;
    applyHighlightStyling();
}

void GraphCanvas::clearHighlight()
{
    if (m_highlightKind == HighlightKind::None)
        return;
    m_highlightKind = HighlightKind::None;
    m_highlightId = 0;
    applyHighlightStyling();
}

void GraphCanvas::setIndividualizedVertices(const std::vector<Graph::VertexId>& vertices)
{
    m_individualizedVertices = vertices;
    std::sort(m_individualizedVertices.begin(), m_individualizedVertices.end());
    m_individualizedVertices.erase(
        std::unique(m_individualizedVertices.begin(), m_individualizedVertices.end()),
        m_individualizedVertices.end());

    for (std::size_t i = 0; i < m_vertexItems.size(); ++i)
        updateVertexToolTip(i);
    applyHighlightStyling();
}

bool GraphCanvas::isIndividualized(Graph::VertexId vertex) const
{
    return std::find(m_individualizedVertices.begin(), m_individualizedVertices.end(), vertex) !=
           m_individualizedVertices.end();
}

void GraphCanvas::setAlgebraOverlay(const GraphAlgebraOverlay& overlay)
{
    m_algebraOverlay = overlay;

    for (std::size_t i = 0; i < m_vertexItems.size(); ++i)
        updateVertexToolTip(i);

    applyHighlightStyling();
    updateAlgebraOverlayLabel();
}

void GraphCanvas::clearAlgebraOverlay()
{
    m_algebraOverlay = GraphAlgebraOverlay{};
    for (std::size_t i = 0; i < m_vertexItems.size(); ++i)
        updateVertexToolTip(i);
    applyHighlightStyling();
    updateAlgebraOverlayLabel();
}

void GraphCanvas::setAlgebraSelectedVertex(std::optional<Graph::VertexId> vertex)
{
    if (m_scene == nullptr)
        return;

    // Avoid feeding the change back into onSceneSelectionChanged: the Algebra
    // panel is the source of this selection update.
    QSignalBlocker blocker(m_scene);
    m_scene->clearSelection();
    if (vertex.has_value() && static_cast<std::size_t>(*vertex) < m_vertexItems.size()) {
        if (auto* item = m_vertexItems[*vertex]; item != nullptr)
            item->setSelected(true);
    }
}

bool GraphCanvas::isInAlgebraOrbit(Graph::VertexId vertex) const
{
    return std::find(m_algebraOverlay.orbitVertices.begin(),
                     m_algebraOverlay.orbitVertices.end(),
                     vertex) != m_algebraOverlay.orbitVertices.end();
}

bool GraphCanvas::hasAlgebraAction() const
{
    return !m_algebraOverlay.actionMapping.empty() ||
           m_algebraOverlay.actionDomain.has_value() ||
           m_algebraOverlay.actionImage.has_value();
}

void GraphCanvas::updateAlgebraOverlayLabel()
{
    if (m_algebraOverlayLabel == nullptr)
        return;

    if (m_algebraOverlay.infoText.trimmed().isEmpty()) {
        m_algebraOverlayLabel->hide();
        return;
    }

    m_algebraOverlayLabel->setText(m_algebraOverlay.infoText);
    m_algebraOverlayLabel->adjustSize();
    m_algebraOverlayLabel->move(10, 10);
    m_algebraOverlayLabel->show();
    m_algebraOverlayLabel->raise();
}

std::optional<Graph::ColorId> GraphCanvas::vertexClass(Graph::VertexId v) const
{
    if (v >= m_vertexColorIds.size())
        return std::nullopt;
    return m_vertexColorIds[v];
}

void GraphCanvas::applyHighlightStyling()
{
    const bool orbitActive = !m_algebraOverlay.orbitVertices.empty() &&
                             m_algebraOverlay.orbitColorId.has_value();
    const bool actionActive = hasAlgebraAction();

    // Vertices
    for (std::size_t i = 0; i < m_vertexItems.size(); ++i) {
        auto* item = m_vertexItems[i];
        if (!item) continue;

        const Graph::VertexId vertex = item->vertexId();
        const bool hasClass = i < m_vertexColorIds.size();
        const Graph::ColorId classId = hasClass ? m_vertexColorIds[i] : 0;
        const bool inOrbit = isInAlgebraOrbit(vertex);
        QColor border = DefaultVertexBorder;
        qreal borderWidth = 2.0;
        qreal opacity = 1.0;
        QColor brush = classColor(classId);

        if (m_highlightKind == HighlightKind::VertexClass) {
            if (hasClass && classId == m_highlightId) {
                border = QColor(15, 20, 25);
                borderWidth = 4.0;
            } else {
                opacity = 0.16;
            }
        } else if (m_highlightKind == HighlightKind::EdgeRelation) {
            opacity = 0.30;
        }

        if (orbitActive) {
            if (inOrbit) {
                brush = orbitColor(*m_algebraOverlay.orbitColorId);
                border = brush.darker(165);
                borderWidth = std::max(borderWidth, 3.5);
                opacity = 1.0;
            } else if (m_highlightKind == HighlightKind::None) {
                opacity = 0.40;
            }
        }

        if (isIndividualized(vertex) && opacity > 0.5) {
            border = QColor(255, 176, 0);
            borderWidth = std::max(borderWidth, 4.0);
        }

        if (actionActive) {
            for (const auto& [from, to] : m_algebraOverlay.actionMapping) {
                if (vertex == from || vertex == to) {
                    border = QColor(0, 150, 136);
                    borderWidth = std::max(borderWidth, 3.5);
                    opacity = 1.0;
                    break;
                }
            }
            if (m_algebraOverlay.actionDomain.has_value() &&
                vertex == *m_algebraOverlay.actionDomain) {
                border = QColor(255, 111, 0);
                borderWidth = std::max(borderWidth, 4.5);
                opacity = 1.0;
            }
            if (m_algebraOverlay.actionImage.has_value() &&
                vertex == *m_algebraOverlay.actionImage) {
                border = QColor(156, 39, 176);
                borderWidth = std::max(borderWidth, 4.5);
                opacity = 1.0;
            }
        }

        if (m_algebraOverlay.selectedPoint.has_value() &&
            vertex == *m_algebraOverlay.selectedPoint) {
            border = QColor(0, 188, 212);
            borderWidth = std::max(borderWidth, 4.5);
            opacity = 1.0;
        }

        item->setBrush(QBrush(brush));
        item->setPen(QPen(border, borderWidth));
        item->setOpacity(opacity);
    }

    // Edges
    for (std::size_t i = 0; i < m_edgeItems.size(); ++i) {
        auto* item = m_edgeItems[i];
        if (!item) continue;

        const bool hasRelation = m_hasEdgeColors && i < m_edgeColorIds.size();
        const Graph::ColorId relationId = hasRelation ? m_edgeColorIds[i] : 0;
        QColor color = hasRelation ? relationColor(relationId) : DefaultEdgeColor;
        qreal width = m_edgeThickness + (hasRelation ? 1.0 : 0.0);
        qreal opacity = 1.0;

        if (m_highlightKind == HighlightKind::EdgeRelation) {
            if (hasRelation && relationId == m_highlightId) {
                width = m_edgeThickness + 3.5;
            } else {
                opacity = 0.10;
            }
        } else if (m_highlightKind == HighlightKind::VertexClass) {
            opacity = 0.12;
        }

        QPen pen(color, width);
        pen.setCapStyle(Qt::RoundCap);
        item->setPen(pen);
        item->setOpacity(opacity);
    }

    if (m_scene)
        m_scene->update();
}

void GraphCanvas::updateVertexToolTip(std::size_t vertexIndex)
{
    if (vertexIndex >= m_vertexItems.size() || !m_vertexItems[vertexIndex])
        return;

    const Graph::VertexId v = m_vertexItems[vertexIndex]->vertexId();
    const Graph::ColorId cls = (vertexIndex < m_vertexColorIds.size()) ? m_vertexColorIds[vertexIndex] : 0;
    const std::size_t deg = (vertexIndex < m_vertexDegrees.size()) ? m_vertexDegrees[vertexIndex] : 0;

    QString tooltip = QStringLiteral("Vertex %1\nClass: %2\nDegree: %3")
            .arg(v)
            .arg(cls)
            .arg(deg);
    if (isIndividualized(v))
        tooltip += QStringLiteral("\nIndividualized along current branch");
    if (m_algebraOverlay.selectedPoint.has_value() && *m_algebraOverlay.selectedPoint == v)
        tooltip += QStringLiteral("\nAlgebra: selected point");
    if (!m_algebraOverlay.orbitVertices.empty() && isInAlgebraOrbit(v))
        tooltip += QStringLiteral("\nAlgebra: in selected orbit");
    for (const auto& [from, to] : m_algebraOverlay.actionMapping) {
        if (from == v) {
            tooltip += QStringLiteral("\nAlgebra generator action: %1 -> %2").arg(from).arg(to);
            break;
        }
    }
    m_vertexItems[vertexIndex]->setToolTip(tooltip);
    // The vertex number label is a child item and is the topmost item under
    // the cursor, so it needs the same tooltip or Qt will suppress the
    // parent's tooltip while hovering over the label.
    for (QGraphicsItem* child : m_vertexItems[vertexIndex]->childItems())
        child->setToolTip(tooltip);
}

void GraphCanvas::updateEdgeToolTip(std::size_t edgeIndex)
{
    if (edgeIndex >= m_edgeItems.size() || !m_edgeItems[edgeIndex])
        return;

    auto* item = m_edgeItems[edgeIndex];
    const Graph::VertexId u = item->source()->vertexId();
    const Graph::VertexId v = item->dest()->vertexId();

    QString text = QStringLiteral("Edge (%1, %2)").arg(u).arg(v);
    if (m_hasEdgeColors && edgeIndex < m_edgeColorIds.size()) {
        text += QStringLiteral("\nRelation: R_%1").arg(m_edgeColorIds[edgeIndex]);
    }
    item->setToolTip(text);
}

double GraphCanvas::computeVertexRadius(std::size_t /*vertexIndex*/, std::size_t degree) const
{
    if (!m_variableVertexSize) {
        return m_vertexRadius;
    }
    const double factor = 0.75 + 0.25 * static_cast<double>(degree);
    return std::clamp(m_vertexRadius * factor, 8.0, 64.0);
}

void GraphCanvas::updateVertexLabelPosition(QGraphicsSimpleTextItem* text, double radius) const
{
    if (!text) return;
    QFont f = text->font();
    const int pt = std::clamp(static_cast<int>(std::lround(radius * 0.55)), 7, 18);
    f.setPointSize(pt);
    text->setFont(f);
    const QRectF bounds = text->boundingRect();
    text->setPos(-bounds.width() / 2.0, -bounds.height() / 2.0);
}

void GraphCanvas::setVariableVertexSize(bool enabled)
{
    if (m_variableVertexSize == enabled) return;
    m_variableVertexSize = enabled;
    applyGraphStyle();
}

void GraphCanvas::setVertexRadius(double radius)
{
    const double clamped = std::clamp(radius, 5.0, 80.0);
    if (std::abs(m_vertexRadius - clamped) < 1e-6) return;
    m_vertexRadius = clamped;
    applyGraphStyle();
}

void GraphCanvas::setEdgeThickness(double width)
{
    const double clamped = std::clamp(width, 0.5, 15.0);
    if (std::abs(m_edgeThickness - clamped) < 1e-6) return;
    m_edgeThickness = clamped;
    applyGraphStyle();
}

void GraphCanvas::applyGraphStyle()
{
    for (std::size_t i = 0; i < m_vertexItems.size(); ++i) {
        auto* vItem = m_vertexItems[i];
        if (!vItem) continue;

        const std::size_t deg = (i < m_vertexDegrees.size()) ? m_vertexDegrees[i] : 0;
        const double r = computeVertexRadius(i, deg);

        if (auto* ellipse = dynamic_cast<QGraphicsEllipseItem*>(vItem)) {
            ellipse->setRect(-r, -r, 2.0 * r, 2.0 * r);
        }

        for (QGraphicsItem* child : vItem->childItems()) {
            if (auto* label = dynamic_cast<QGraphicsSimpleTextItem*>(child)) {
                updateVertexLabelPosition(label, r);
            }
        }
    }

    applyHighlightStyling();
}

void GraphCanvas::applyZoom(double factor)
{
    constexpr double minZoom = 0.05;
    constexpr double maxZoom = 25.0;

    const double newZoom = m_currentZoom * factor;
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

void GraphCanvas::mouseMoveEvent(QMouseEvent* event)
{
    QGraphicsView::mouseMoveEvent(event);

    QGraphicsItem* item = itemAt(event->position().toPoint());
    VertexItem* vItem = nullptr;
    while (item != nullptr && vItem == nullptr) {
        vItem = dynamic_cast<VertexItem*>(item);
        item = item->parentItem();
    }

    std::optional<Graph::VertexId> hovered;
    if (vItem != nullptr)
        hovered = vItem->vertexId();

    if (hovered != m_hoveredVertex) {
        m_hoveredVertex = hovered;
        if (hovered.has_value())
            emit vertexHovered(*hovered);
        else
            emit vertexHoverCleared();
    }
}

void GraphCanvas::leaveEvent(QEvent* event)
{
    if (m_hoveredVertex.has_value()) {
        m_hoveredVertex.reset();
        emit vertexHoverCleared();
    }
    QGraphicsView::leaveEvent(event);
}

void GraphCanvas::resizeEvent(QResizeEvent* event)
{
    QGraphicsView::resizeEvent(event);
    if (m_algebraOverlayLabel != nullptr && m_algebraOverlayLabel->isVisible())
        m_algebraOverlayLabel->move(10, 10);
}

void GraphCanvas::onSceneSelectionChanged()
{
    const QList<QGraphicsItem*> selected = m_scene->selectedItems();
    if (selected.isEmpty()) {
        emit selectionCleared();
        return;
    }

    for (QGraphicsItem* item : selected) {
        auto* vItem = dynamic_cast<VertexItem*>(item);
        if (vItem) {
            emit vertexSelected(vItem->vertexId());
            return;
        }
    }
}

} // namespace QuasiLab::UI
