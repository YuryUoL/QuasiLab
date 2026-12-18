#pragma once

#include "quasilab/graph/Graph.h"

#include <QGraphicsView>
#include <QString>
#include <vector>
#include <optional>
#include <utility>

class QGraphicsScene;
class QGraphicsSimpleTextItem;
class QLabel;
class QWheelEvent;
class QKeyEvent;
class QMouseEvent;
class QEvent;
class QResizeEvent;

namespace QuasiLab::UI
{

    class VertexItem;
    class EdgeItem;

    struct GraphAlgebraOverlay
    {
        std::optional<Graph::VertexId> selectedPoint;
        std::vector<Graph::VertexId> orbitVertices;
        std::optional<Graph::ColorId> orbitColorId;
        std::vector<std::pair<Graph::VertexId, Graph::VertexId>> actionMapping;
        std::optional<Graph::VertexId> actionDomain;
        std::optional<Graph::VertexId> actionImage;
        QString infoText;
    };

    class GraphCanvas : public QGraphicsView
    {
        Q_OBJECT

    public:
        explicit GraphCanvas(QWidget *parent = nullptr);
        ~GraphCanvas() override = default;

        void renderGraph(const Graph::Graph &graph);
        void updateColors(const std::vector<Graph::ColorId> &colors);
        void updateEdgeColors(const std::vector<Graph::ColorId> &edgeColors);
        void resetEdgeColors();
        void clearCanvas();
        void fitGraphInView();

        void highlightVertexClass(Graph::ColorId classId);
        void highlightEdgeRelation(Graph::ColorId relationId);
        void clearHighlight();
        void setIndividualizedVertices(const std::vector<Graph::VertexId> &vertices);

        // Shared Algebra View overlay: selected point, selected orbit colors,
        // generator action mapping (domain/image and moved-point mapping), and
        // an unobtrusive in-viewport mathematical caption.
        void setAlgebraOverlay(const GraphAlgebraOverlay &overlay);
        void clearAlgebraOverlay();
        void setAlgebraSelectedVertex(std::optional<Graph::VertexId> vertex);

        [[nodiscard]] std::optional<Graph::ColorId> vertexClass(Graph::VertexId v) const;

        void zoomIn();
        void zoomOut();
        void resetZoom();

        void setVariableVertexSize(bool enabled);
        bool variableVertexSize() const noexcept { return m_variableVertexSize; }

        void setVertexRadius(double radius);
        double vertexRadius() const noexcept { return m_vertexRadius; }

        void setEdgeThickness(double width);
        double edgeThickness() const noexcept { return m_edgeThickness; }

        void applyGraphStyle();

    signals:
        void vertexSelected(Graph::VertexId v);
        void vertexHovered(Graph::VertexId v);
        void vertexHoverCleared();
        void selectionCleared();

    protected:
        void wheelEvent(QWheelEvent *event) override;
        void keyPressEvent(QKeyEvent *event) override;
        void mousePressEvent(QMouseEvent *event) override;
        void mouseReleaseEvent(QMouseEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void leaveEvent(QEvent *event) override;
        void resizeEvent(QResizeEvent *event) override;

    private slots:
        void onSceneSelectionChanged();

    private:
        enum class HighlightKind {
            None,
            VertexClass,
            EdgeRelation
        };

        void applyZoom(double factor);

        void updateVertexLabelPosition(QGraphicsSimpleTextItem *text, double radius) const;
        void updateVertexToolTip(std::size_t vertexIndex);
        void updateEdgeToolTip(std::size_t edgeIndex);
        void applyHighlightStyling();
        [[nodiscard]] bool isIndividualized(Graph::VertexId vertex) const;
        [[nodiscard]] bool isInAlgebraOrbit(Graph::VertexId vertex) const;
        [[nodiscard]] bool hasAlgebraAction() const;
        void updateAlgebraOverlayLabel();
        double computeVertexRadius(std::size_t vertexIndex, std::size_t degree) const;

        bool m_variableVertexSize = false;
        double m_vertexRadius = 18.0;
        double m_edgeThickness = 2.5;
        std::vector<std::size_t> m_vertexDegrees;

        HighlightKind m_highlightKind{HighlightKind::None};
        Graph::ColorId m_highlightId{0};
        std::optional<Graph::VertexId> m_hoveredVertex;
        bool m_hasEdgeColors{false};
        std::vector<Graph::VertexId> m_individualizedVertices;
        GraphAlgebraOverlay m_algebraOverlay;
        QLabel *m_algebraOverlayLabel{nullptr};

        QGraphicsScene *m_scene{nullptr};
        std::vector<VertexItem *> m_vertexItems;
        std::vector<EdgeItem *> m_edgeItems; // Exactly mirrors graph.edges() order
        std::vector<Graph::ColorId> m_vertexColorIds;
        std::vector<Graph::ColorId> m_edgeColorIds;
        double m_currentZoom{1.0};
    };

} // namespace QuasiLab::UI