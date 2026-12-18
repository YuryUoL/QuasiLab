#include "quasilab/ui/MainWindow.h"
#include "quasilab/graph/Generators.h"
#include "quasilab/wl/WLAlgorithmAdapter.h"
#include "quasilab/wl/TwoWLAlgorithmAdapter.h"
#include "quasilab/ui/canvas/GraphCanvas.h"
#include "quasilab/ui/panels/ExplorerDock.h"
#include "quasilab/ui/panels/InspectorDock.h"
#include "quasilab/ui/panels/PartitionDock.h"
#include "quasilab/ui/panels/ConsoleDock.h"
#include "quasilab/ui/panels/DebuggerDock.h"
#include "quasilab/ui/panels/SearchTreeDock.h"
#include "quasilab/ui/panels/AlgebraPanel.h"
#include "quasilab/ui/commands/GraphCommands.h"
#include "quasilab/ui/commands/AlgorithmCommands.h"
#include "quasilab/ui/commands/GroupCommands.h"
#include "quasilab/ui/commands/UiCommands.h"
#include "quasilab/ui/commands/TreeCommands.h"

#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QStatusBar>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QSplitter>
#include <QSignalBlocker>
#include <QTimer>
#include <algorithm>
#include <format>

namespace QuasiLab::UI
{

    MainWindow::MainWindow(QWidget *parent)
        : QMainWindow(parent)
    {
        setObjectName("QuasiLabMainWindow");
        setWindowTitle(tr("QuasiLab — Graph Isomorphism Research Laboratory"));
        resize(1650, 1020);

        setupUi();
        setupCommands();
    }

    MainWindow::~MainWindow() = default;

    void MainWindow::setupUi()
    {
        setDockNestingEnabled(true);
        setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::South);

        // Persistent dual view: Graph View (left) and Algebra View (right)
        // stay visible simultaneously in a resizable splitter.
        m_canvas = new GraphCanvas(this);
        m_algebraPanel = new AlgebraPanel(&m_groupSession, this);
        m_workspaceSplitter = new QSplitter(Qt::Horizontal, this);
        m_workspaceSplitter->setObjectName("WorkspaceSplitter");
        m_workspaceSplitter->addWidget(m_canvas);
        m_workspaceSplitter->addWidget(m_algebraPanel);
        m_workspaceSplitter->setStretchFactor(0, 3);
        m_workspaceSplitter->setStretchFactor(1, 2);
        m_workspaceSplitter->setCollapsible(0, false);
        m_workspaceSplitter->setCollapsible(1, false);
        m_workspaceSplitter->setSizes({920, 460});
        setCentralWidget(m_workspaceSplitter);

        connect(m_algebraPanel, &AlgebraPanel::highlightChanged,
                this, &MainWindow::onAlgebraHighlightChanged);
        connect(m_algebraPanel, &AlgebraPanel::messageEmitted,
                this, &MainWindow::onAlgebraMessage);

        m_explorerDock = new ExplorerDock(this);
        m_inspectorDock = new InspectorDock(this);
        m_partitionDock = new PartitionDock(this);
        m_consoleDock = new ConsoleDock(this);
        m_debuggerDock = new DebuggerDock(this);
        m_searchTreeDock = new SearchTreeDock(this);

        addDockWidget(Qt::LeftDockWidgetArea, m_explorerDock);
        addDockWidget(Qt::RightDockWidgetArea, m_inspectorDock);
        addDockWidget(Qt::RightDockWidgetArea, m_searchTreeDock);
        // Split first while Inspector is the active right-area dock, then add
        // Partition and tabify it with Inspector. Splitting a tabified dock
        // before the window is shown can drop both docks from the layout.
        splitDockWidget(m_inspectorDock, m_searchTreeDock, Qt::Horizontal);
        addDockWidget(Qt::RightDockWidgetArea, m_partitionDock);
        tabifyDockWidget(m_inspectorDock, m_partitionDock);
        m_inspectorDock->raise();
        resizeDocks({m_inspectorDock, m_searchTreeDock}, {340, 360}, Qt::Horizontal);

        addDockWidget(Qt::BottomDockWidgetArea, m_consoleDock);
        addDockWidget(Qt::BottomDockWidgetArea, m_debuggerDock);

        tabifyDockWidget(m_consoleDock, m_debuggerDock);
        m_consoleDock->raise();

        connect(m_canvas, &GraphCanvas::vertexSelected, this, &MainWindow::onVertexSelected);
        connect(m_canvas, &GraphCanvas::selectionCleared, this, &MainWindow::onSelectionCleared);
        connect(m_canvas, &GraphCanvas::vertexHovered, this, [this](Graph::VertexId v)
        {
            const Graph::Graph *graph = displayedGraph();
            if (graph == nullptr)
                return;

            QString message;
            const auto cls = m_canvas->vertexClass(v);
            if (cls.has_value())
            {
                message = tr("Vertex %1  |  Class %2  |  Degree %3")
                              .arg(v)
                              .arg(*cls)
                              .arg(graph->degree(v));
            }
            else
            {
                message = tr("Vertex %1  |  Degree %2")
                              .arg(v)
                              .arg(graph->degree(v));
            }

            if (m_viewingTreeNode.has_value())
            {
                const auto individualized = currentIndividualizedVertices(*m_viewingTreeNode);
                if (std::find(individualized.begin(), individualized.end(), v) != individualized.end())
                    message += tr("  |  Individualized");
            }
            statusBar()->showMessage(message);
        });
        connect(m_canvas, &GraphCanvas::vertexHoverCleared, this, [this]()
        { statusBar()->clearMessage(); });

        connect(m_partitionDock, &PartitionDock::vertexClassSelected, this,
                [this](Graph::ColorId classId)
        {
            m_canvas->highlightVertexClass(classId);
            statusBar()->showMessage(tr("Highlighting vertex class %1").arg(classId), 2500);
        });
        connect(m_partitionDock, &PartitionDock::edgeRelationSelected, this,
                [this](Graph::ColorId relationId)
        {
            m_canvas->highlightEdgeRelation(relationId);
            statusBar()->showMessage(tr("Highlighting edge relation R_%1").arg(relationId), 2500);
        });
        connect(m_partitionDock, &PartitionDock::highlightCleared,
                m_canvas, &GraphCanvas::clearHighlight);

        connect(m_explorerDock, &ExplorerDock::graphSelected, this, &MainWindow::onExplorerGraphSelected);
        connect(m_explorerDock, &ExplorerDock::graphDeleteRequested, this, &MainWindow::onGraphDeleteRequested);
        connect(m_consoleDock, &ConsoleDock::commandEntered, this, &MainWindow::onConsoleCommand);

        connect(m_debuggerDock, &DebuggerDock::runRequested, this, &MainWindow::onAlgorithmRun);
        connect(m_debuggerDock, &DebuggerDock::stepRequested, this, &MainWindow::onAlgorithmStep);
        connect(m_debuggerDock, &DebuggerDock::pauseRequested, this, &MainWindow::onAlgorithmPause);
        connect(m_debuggerDock, &DebuggerDock::resetRequested, this, &MainWindow::onAlgorithmReset);

        connect(m_searchTreeDock, &SearchTreeDock::nodeSelected, this, &MainWindow::onSearchNodeSelected);
        connect(m_searchTreeDock, &SearchTreeDock::resetRequested, this, &MainWindow::onSearchTreeResetRequested);
        connect(m_searchTreeDock, &SearchTreeDock::expandRequested, this, &MainWindow::onSearchTreeExpandRequested);
        connect(m_searchTreeDock, &SearchTreeDock::individualizeRequested, this, &MainWindow::onSearchTreeIndividualizeRequested);

        auto handleAlgorithmEvent = [this](const Execution::AlgorithmEvent &ev)
        {
            QString msg = QString::fromStdString(ev.description);
            m_debuggerDock->setStepNumber(static_cast<int>(ev.stepIndex));
            m_debuggerDock->logMessage(msg);
            m_consoleDock->appendOutput(msg);

            updatePartitionDisplay();
            syncGroupSessionGraph(false);
            applyAlgebraOverlay();

            statusBar()->showMessage(msg, 2500);
        };
        m_runner.setEventCallback(handleAlgorithmEvent);
        m_treeRunner.setEventCallback(handleAlgorithmEvent);

        createMenus();
        createToolBars();
        createStatusBar();
        applyWorkspaceModeLayout();

        setActiveGraph("p_8", "Path P8", Graph::Generators::makePath(8));
    }

    void MainWindow::updatePartitionDisplay()
    {
        m_canvas->clearHighlight();
        if (m_viewingTreeNode.has_value())
        {
            const auto *node = m_searchTree.node(*m_viewingTreeNode);
            if (node != nullptr)
            {
                if (m_treeWorkingActive && m_treeWorkingNodeId == node->id)
                {
                    if (node->algorithm == Search::AlgorithmKind::WL1)
                    {
                        const auto &colors = m_treeWorkingGraph.colors();
                        m_canvas->resetEdgeColors();
                        m_canvas->updateColors(colors);
                        m_partitionDock->displayVertexPartition(colors);
                    }
                    else
                    {
                        auto *adapter = dynamic_cast<Algorithms::WL::TwoWLAlgorithmAdapter *>(
                            m_treeRunner.currentAlgorithm());
                        if (adapter != nullptr)
                        {
                            const auto diagVerts = adapter->solver().diagonalVertexColors();
                            const auto edgeCols = adapter->solver().edgeColors();
                            m_canvas->updateColors(diagVerts);
                            m_canvas->updateEdgeColors(edgeCols);
                            m_partitionDock->displayTwoWLPartition(diagVerts,
                                                                   m_treeWorkingGraph.edges(),
                                                                   edgeCols,
                                                                   adapter->solver().numPairClasses());
                        }
                    }
                    return;
                }

                if (node->algorithm == Search::AlgorithmKind::WL1)
                {
                    m_canvas->resetEdgeColors();
                    m_canvas->updateColors(node->vertexClasses);
                    m_partitionDock->displayVertexPartition(node->vertexClasses);
                }
                else
                {
                    m_canvas->updateColors(node->vertexClasses);
                    m_canvas->updateEdgeColors(node->edgeClasses);
                    m_partitionDock->displayTwoWLPartition(node->vertexClasses,
                                                           node->graph.edges(),
                                                           node->edgeClasses,
                                                           node->numPairClasses);
                }
                return;
            }
        }
        auto it = m_graphStore.find(m_activeGraphId);
        if (it == m_graphStore.end())
        {
            m_partitionDock->clear();
            return;
        }

        const auto &graph = it->second;

        if (m_currentAlgoType == AlgorithmType::WL_1D)
        {
            // 1-WL: Neutral edges, vertex colors painted, dock shows vertex classes
            m_canvas->resetEdgeColors();
            m_canvas->updateColors(graph.colors());
            m_partitionDock->displayVertexPartition(graph.colors());
        }
        else if (m_currentAlgoType == AlgorithmType::WL_2D)
        {
            // 2-WL: Vertices colored by diagonal classes, edges colored by 2-WL relation classes
            auto *adapter = dynamic_cast<Algorithms::WL::TwoWLAlgorithmAdapter *>(m_runner.currentAlgorithm());
            if (adapter)
            {
                auto diagVerts = adapter->solver().diagonalVertexColors();
                auto edgeCols = adapter->solver().edgeColors();
                m_canvas->updateColors(diagVerts);
                m_canvas->updateEdgeColors(edgeCols);
                m_partitionDock->displayTwoWLPartition(diagVerts, graph.edges(), edgeCols, adapter->solver().numPairClasses());
            }
        }
    }

    void MainWindow::setupAlgorithmForActiveGraph()
    {
        auto it = m_graphStore.find(m_activeGraphId);
        if (it == m_graphStore.end())
            return;

        if (m_currentAlgoType == AlgorithmType::WL_1D)
        {
            // Reset graph vertex colors back to 0 so 1-WL starts completely fresh
            it->second.setColors(std::vector<Graph::ColorId>(it->second.numVertices(), 0));
            m_runner.setAlgorithm(std::make_unique<Algorithms::WL::WLAlgorithmAdapter>(it->second));
            if (m_actReset)
                m_actReset->setText(tr("Reset (1-WL)"));
        }
        else
        {
            // 2-WL constructor automatically ignores vertex colors and starts from pure (0,1,2) relations
            m_runner.setAlgorithm(std::make_unique<Algorithms::WL::TwoWLAlgorithmAdapter>(it->second));
            if (m_actReset)
                m_actReset->setText(tr("Reset (2-WL)"));
        }

        m_debuggerDock->setAlgorithmName(QString::fromStdString(m_runner.algorithmName()));
        m_debuggerDock->setStepNumber(0);
        updatePartitionDisplay();
    }

    void MainWindow::onAlgorithmTypeChanged(int index)
    {
        deactivateSearchTreeView();
        m_currentAlgoType = (index == 0) ? AlgorithmType::WL_1D : AlgorithmType::WL_2D;
        setupAlgorithmForActiveGraph();
        resetSearchTree(false);
        syncGroupSessionGraph(false);
        applyAlgebraOverlay();
        m_consoleDock->appendOutput(tr("[Mode Switch] Switched active algorithm to %1.")
                                        .arg(QString::fromStdString(m_runner.algorithmName())));
    }

    void MainWindow::setupCommands()
    {
        using namespace Commands;

        m_graphCommands = std::make_unique<GraphCommands>(GraphCommands::Context{
            .activeGraphId = [this]() { return m_activeGraphId; },
            .findGraph = [this](const std::string &id) -> const Graph::Graph *
            {
                auto it = m_graphStore.find(id);
                return (it == m_graphStore.end()) ? nullptr : &it->second;
            },
            .setActiveGraph = [this](std::string id, std::string name, Graph::Graph g)
            {
                setActiveGraph(id, name, std::move(g));
            },
            .deleteGraph = [this](const std::string &id) { deleteGraph(id); },
        });
        m_graphCommands->registerInto(m_dispatcher);

        m_algorithmCommands = std::make_unique<AlgorithmCommands>(AlgorithmCommands::Context{
            .selectMode = [this](int index) { m_comboAlgorithmSelector->setCurrentIndex(index); },
            .step = [this]() { onAlgorithmStep(); },
            .run = [this]() { onAlgorithmRun(); },
            .reset = [this]() { onAlgorithmReset(); },
        });
        m_algorithmCommands->registerInto(m_dispatcher);

        m_groupCommands = std::make_unique<GroupCommands>(GroupCommands::Context{
            .session = &m_groupSession,
            .refreshUi = [this]()
            {
                if (m_algebraPanel != nullptr)
                    m_algebraPanel->refreshFromSession();
                applyAlgebraOverlay();
            },
        });
        m_groupCommands->registerInto(m_dispatcher);

        m_uiCommands = std::make_unique<UiCommands>(UiCommands::Context{
            .clearConsole = [this]() { m_consoleDock->clearOutput(); },
            .variableVertexSize = [this]() { return m_canvas->variableVertexSize(); },
            .setVariableVertexSize = [this](bool enabled)
            {
                m_canvas->setVariableVertexSize(enabled);
                syncVariableVertexSizeUi(enabled);
            },
            .setVertexRadius = [this](double radius) { m_canvas->setVertexRadius(radius); },
            .vertexRadius = [this]() { return m_canvas->vertexRadius(); },
            .setEdgeThickness = [this](double width) { m_canvas->setEdgeThickness(width); },
            .edgeThickness = [this]() { return m_canvas->edgeThickness(); },
        });
        m_uiCommands->registerInto(m_dispatcher);

        m_treeCommands = std::make_unique<TreeCommands>(m_searchTree, TreeCommands::Context{
            .resetTree = [this]() { resetSearchTree(true); },
            .refreshDock = [this]() { refreshSearchTreeDock(); },
            .viewNode = [this](int nodeId) { viewSearchNode(nodeId); },
        });
        m_treeCommands->registerInto(m_dispatcher);
    }

    void MainWindow::refreshSearchTreeDock()
    {
        if (m_searchTreeDock == nullptr)
            return;
        if (m_searchTree.empty())
            m_searchTreeDock->clear();
        else
            m_searchTreeDock->rebuild(m_searchTree, m_searchTree.currentNodeId());
    }

    const Graph::Graph *MainWindow::displayedGraph() const
    {
        if (m_viewingTreeNode.has_value())
        {
            if (const auto *node = m_searchTree.node(*m_viewingTreeNode))
                return &node->graph;
        }
        auto it = m_graphStore.find(m_activeGraphId);
        return (it == m_graphStore.end()) ? nullptr : &it->second;
    }

    std::vector<Graph::VertexId> MainWindow::currentIndividualizedVertices(int nodeId) const
    {
        std::vector<Graph::VertexId> result;
        const auto path = m_searchTree.pathToNode(nodeId);
        for (int pathNodeId : path)
        {
            const auto *pathNode = m_searchTree.node(pathNodeId);
            if (pathNode != nullptr && pathNode->individualizedVertex.has_value())
                result.push_back(*pathNode->individualizedVertex);
        }
        return result;
    }

    void MainWindow::initializeTreeWorkingRefinement()
    {
        if (!m_viewingTreeNode.has_value())
            return;
        const auto *node = m_searchTree.node(*m_viewingTreeNode);
        if (node == nullptr)
            return;

        m_treeWorkingGraph = node->graph;
        m_treeWorkingNodeId = node->id;
        m_treeWorkingActive = true;

        if (node->algorithm == Search::AlgorithmKind::WL1)
        {
            std::vector<Graph::ColorId> initial = node->initialVertexClasses;
            if (initial.size() != node->graph.numVertices())
                initial = node->vertexClasses;
            m_treeWorkingGraph.setColors(std::move(initial));
            m_treeRunner.setAlgorithm(
                std::make_unique<Algorithms::WL::WLAlgorithmAdapter>(m_treeWorkingGraph));
        }
        else
        {
            const std::size_t n = node->graph.numVertices();
            std::vector<Graph::ColorId> initial = node->initialPairColors;
            if (initial.size() != n * n)
                initial = node->pairColors;
            m_treeRunner.setAlgorithm(
                std::make_unique<Algorithms::WL::TwoWLAlgorithmAdapter>(
                    m_treeWorkingGraph, std::move(initial)));
        }

        m_debuggerDock->setAlgorithmName(QString::fromStdString(m_treeRunner.algorithmName()));
        m_debuggerDock->setStepNumber(0);
    }

    bool MainWindow::viewSearchNode(int nodeId)
    {
        if (!m_searchTree.setCurrentNode(nodeId))
            return false;
        const auto *node = m_searchTree.node(nodeId);
        if (node == nullptr)
            return false;

        m_treeRunner.setAlgorithm(nullptr);
        m_treeWorkingActive = false;
        m_treeWorkingNodeId = -1;
        m_viewingTreeNode = nodeId;
        m_canvas->renderGraph(node->graph);
        updatePartitionDisplay();
        m_canvas->setIndividualizedVertices(currentIndividualizedVertices(nodeId));
        applyAlgebraOverlay();
        m_inspectorDock->clear();
        refreshSearchTreeDock();
        statusBar()->showMessage(tr("Viewing search node #%1 (%2, depth %3, %4 vertex classes)")
                                     .arg(node->id)
                                     .arg(QString::fromLatin1(Search::algorithmName(node->algorithm)))
                                     .arg(node->depth)
                                     .arg(Search::vertexClassCount(*node)),
                                 3000);
        return true;
    }

    void MainWindow::deactivateSearchTreeView()
    {
        if (!m_viewingTreeNode.has_value())
            return;
        m_treeRunner.setAlgorithm(nullptr);
        m_treeWorkingActive = false;
        m_treeWorkingNodeId = -1;
        m_viewingTreeNode.reset();
        auto it = m_graphStore.find(m_activeGraphId);
        if (it != m_graphStore.end())
        {
            m_canvas->renderGraph(it->second);
            updatePartitionDisplay();
            applyAlgebraOverlay();
            m_inspectorDock->clear();
        }
        refreshSearchTreeDock();
    }

    void MainWindow::resetSearchTree(bool viewRoot)
    {
        const bool wasViewing = m_viewingTreeNode.has_value();
        m_treeRunner.setAlgorithm(nullptr);
        m_treeWorkingActive = false;
        m_treeWorkingNodeId = -1;
        m_viewingTreeNode.reset();

        auto it = m_graphStore.find(m_activeGraphId);
        if (it == m_graphStore.end())
        {
            m_searchTree.clear();
            refreshSearchTreeDock();
            return;
        }

        const auto kind = (m_currentAlgoType == AlgorithmType::WL_1D)
            ? Search::AlgorithmKind::WL1
            : Search::AlgorithmKind::WL2;
        m_searchTree.reset(it->second, kind);
        refreshSearchTreeDock();

        if (viewRoot && !m_searchTree.empty())
        {
            viewSearchNode(m_searchTree.rootId());
        }
        else if (wasViewing)
        {
            m_canvas->renderGraph(it->second);
            updatePartitionDisplay();
            applyAlgebraOverlay();
            m_inspectorDock->clear();
        }
    }

    void MainWindow::onSearchNodeSelected(int nodeId)
    {
        viewSearchNode(nodeId);
    }

    void MainWindow::onSearchTreeResetRequested()
    {
        resetSearchTree(true);
        if (!m_searchTree.empty())
            m_consoleDock->appendOutput(tr("[Tree] Search tree reset to root #%1.").arg(m_searchTree.rootId()));
    }

    void MainWindow::onSearchTreeExpandRequested(int nodeId)
    {
        std::string error;
        const std::vector<int> created = m_searchTree.expand(nodeId, std::nullopt, &error);
        if (created.empty())
        {
            const QString message = QString::fromStdString(error.empty() ? "Nothing expanded." : error);
            m_consoleDock->appendOutput(tr("[Tree] %1").arg(message));
            statusBar()->showMessage(message, 3000);
            return;
        }

        refreshSearchTreeDock();
        QStringList listed;
        for (int childId : created)
        {
            const auto *child = m_searchTree.node(childId);
            const Graph::VertexId v = (child != nullptr)
                ? child->individualizedVertex.value_or(0)
                : 0;
            listed << tr("#%1 (v%2)").arg(childId).arg(v);
        }
        const QString message = tr("[Tree] Expanded node #%1 into %2 child(ren): %3")
                                    .arg(nodeId)
                                    .arg(created.size())
                                    .arg(listed.join(", "));
        m_consoleDock->appendOutput(message);
        statusBar()->showMessage(tr("Expanded node #%1 into %2 child(ren).")
                                     .arg(nodeId)
                                     .arg(created.size()),
                                 3000);
    }

    void MainWindow::onSearchTreeIndividualizeRequested(int nodeId, Graph::VertexId vertex)
    {
        std::string error;
        const int childId = m_searchTree.individualize(nodeId, vertex, &error);
        if (childId < 0)
        {
            const QString message = QString::fromStdString(error.empty() ? "Individualization failed." : error);
            m_consoleDock->appendOutput(tr("[Tree] %1").arg(message));
            statusBar()->showMessage(message, 3000);
            return;
        }

        viewSearchNode(childId);
        m_consoleDock->appendOutput(tr("[Tree] Individualized vertex %1 in node #%2 -> node #%3.")
                                        .arg(vertex)
                                        .arg(nodeId)
                                        .arg(childId));
    }

    void MainWindow::onConsoleCommand(const QString &cmd)
    {
        auto res = m_dispatcher.dispatch(cmd.toStdString());
        if (!res.output.empty())
        {
            m_consoleDock->appendOutput(QString::fromStdString(res.output));
        }
    }

    void MainWindow::setActiveGraph(const std::string &id, const std::string &name, Graph::Graph g)
    {
        m_viewingTreeNode.reset();
        m_activeGraphId = id;
        m_activeGraphName = name;
        m_graphNames[id] = name;
        m_graphStore[id] = std::move(g);
        const auto &current = m_graphStore[id];

        m_canvas->renderGraph(current);
        m_explorerDock->addLoadedGraph(QString::fromStdString(id), QString::fromStdString(name),
                                       current.numVertices(), current.numEdges());

        setupAlgorithmForActiveGraph();
        resetSearchTree(false);
        // The active graph is new or reloaded: force a fresh revision so any
        // prior graph-specific algebra verification is invalidated.
        syncGroupSessionGraph(true);
        applyAlgebraOverlay();

        statusBar()->showMessage(tr("Active graph: %1 (|V|=%2, |E|=%3)")
                                     .arg(QString::fromStdString(name))
                                     .arg(current.numVertices())
                                     .arg(current.numEdges()),
                                 3000);
    }

    void MainWindow::syncGroupSessionGraph(bool forceNewRevision)
    {
        auto it = m_graphStore.find(m_activeGraphId);
        if (it == m_graphStore.end())
        {
            m_syncedGraphId.clear();
            m_syncedColors.clear();
            m_syncedNumVertices = 0;
            m_syncedNumEdges = 0;
            m_activeGraphRevision = 0;
            m_groupSession.setActiveGraph(Groups::ActiveGraphInfo{});
            if (m_algebraPanel != nullptr)
                m_algebraPanel->refreshFromSession();
            return;
        }

        auto &graph = it->second;
        const bool changed = forceNewRevision ||
                             m_syncedGraphId != m_activeGraphId ||
                             m_syncedNumVertices != graph.numVertices() ||
                             m_syncedNumEdges != graph.numEdges() ||
                             m_syncedColors != graph.colors();
        if (changed)
        {
            m_activeGraphRevision = ++m_graphRevisionCounter;
            m_syncedGraphId = m_activeGraphId;
            m_syncedNumVertices = graph.numVertices();
            m_syncedNumEdges = graph.numEdges();
            m_syncedColors = graph.colors();
        }

        const std::string &name = m_activeGraphName.empty() ? m_activeGraphId : m_activeGraphName;
        m_groupSession.setActiveGraph(Groups::ActiveGraphInfo{
            .id = m_activeGraphId,
            .name = name,
            .graph = &graph,
            .revision = m_activeGraphRevision,
        });

        if (m_algebraPanel != nullptr)
            m_algebraPanel->refreshFromSession();
    }

    void MainWindow::applyAlgebraOverlay()
    {
        if (m_canvas == nullptr || m_algebraPanel == nullptr)
            return;
        if (m_workspaceMode != WorkspaceMode::AlgebraLaboratory)
        {
            // Keep the graph canvas clean in Graph Algorithms mode. Algebra
            // selection state is preserved inside AlgebraPanel and restored
            // when switching back.
            m_canvas->clearAlgebraOverlay();
            return;
        }
        const GraphAlgebraOverlay overlay = m_algebraPanel->currentOverlay();
        m_canvas->setAlgebraOverlay(overlay);
        if (m_groupSession.hasGroup())
            m_canvas->setAlgebraSelectedVertex(overlay.selectedPoint);
    }

    void MainWindow::applyAlgebraWorkspaceSizing()
    {
        if (m_workspaceMode != WorkspaceMode::AlgebraLaboratory ||
            m_workspaceSplitter == nullptr || m_algebraPanel == nullptr ||
            m_algebraPanel->isHidden())
            return;
        const int total = m_workspaceSplitter->width();
        if (total <= 0)
            return;
        const int minAlg = m_algebraPanel->minimumWidth();
        const int desired = (m_lastAlgebraPanelWidth > 0)
            ? m_lastAlgebraPanelWidth
            : std::max(minAlg, total * 3 / 10);
        const int maxAlg = std::max(minAlg, total - 360);
        const int algWidth = std::clamp(desired, minAlg, maxAlg);
        m_workspaceSplitter->setSizes({std::max(0, total - algWidth), algWidth});
    }

    void MainWindow::applyWorkspaceModeLayout()
    {
        const bool algebraMode = (m_workspaceMode == WorkspaceMode::AlgebraLaboratory);

        // Graph Algorithms mode: original graph + WL docks/layout.
        // Algebra Laboratory mode: graph + Algebra panel; WL-specific docks
        // and algorithm toolbar controls are hidden. Explorer and Console stay
        // useful for graph selection and commands in both workflows.
        const bool showGraphTools = !algebraMode;
        if (m_explorerDock != nullptr)
            m_explorerDock->setVisible(true);
        if (m_consoleDock != nullptr)
            m_consoleDock->setVisible(true);
        if (m_inspectorDock != nullptr)
            m_inspectorDock->setVisible(showGraphTools);
        if (m_partitionDock != nullptr)
            m_partitionDock->setVisible(showGraphTools);
        if (m_searchTreeDock != nullptr)
            m_searchTreeDock->setVisible(showGraphTools);
        if (m_debuggerDock != nullptr)
            m_debuggerDock->setVisible(showGraphTools);

        if (showGraphTools)
        {
            if (m_inspectorDock != nullptr)
                m_inspectorDock->raise();
            if (m_consoleDock != nullptr)
                m_consoleDock->raise();
        }
        else if (m_consoleDock != nullptr)
        {
            m_consoleDock->raise();
        }

        if (m_labelAlgorithm != nullptr)
            m_labelAlgorithm->setVisible(showGraphTools);
        if (m_comboAlgorithmSelector != nullptr)
            m_comboAlgorithmSelector->setVisible(showGraphTools);
        for (QAction *action : m_algorithmToolbarActions)
        {
            if (action != nullptr)
                action->setVisible(showGraphTools);
        }

        // The shared graph canvas stays mounted; the Algebra panel is only
        // present in Algebra Laboratory mode so it never steals graph space
        // during Weisfeiler-Leman work.
        if (m_workspaceSplitter != nullptr && m_algebraPanel != nullptr && m_canvas != nullptr)
        {
            if (algebraMode)
            {
                if (m_algebraPanel->isHidden())
                    m_algebraPanel->show();
                applyAlgebraWorkspaceSizing();
                QTimer::singleShot(0, this, [this]() { applyAlgebraWorkspaceSizing(); });
            }
            else
            {
                if (!m_algebraPanel->isHidden())
                {
                    const auto sizes = m_workspaceSplitter->sizes();
                    if (sizes.size() >= 2 && sizes[1] > 0)
                        m_lastAlgebraPanelWidth = sizes[1];
                    m_algebraPanel->hide();
                }
            }
        }
    }

    void MainWindow::deleteGraph(const std::string &id)
    {
        auto it = m_graphStore.find(id);
        if (it == m_graphStore.end())
            return;

        m_graphStore.erase(it);
        m_explorerDock->removeLoadedGraph(QString::fromStdString(id));

        if (m_activeGraphId == id)
        {
            m_viewingTreeNode.reset();
            if (!m_graphStore.empty())
            {
                const auto &nextId = m_graphStore.begin()->first;
                m_activeGraphId = nextId;
                const auto nameIt = m_graphNames.find(nextId);
                m_activeGraphName = (nameIt != m_graphNames.end()) ? nameIt->second : nextId;
                m_canvas->renderGraph(m_graphStore.begin()->second);
                setupAlgorithmForActiveGraph();
                resetSearchTree(false);
                syncGroupSessionGraph(true);
                applyAlgebraOverlay();
            }
            else
            {
                m_activeGraphId.clear();
                m_activeGraphName.clear();
                m_treeRunner.setAlgorithm(nullptr);
                m_treeWorkingActive = false;
                m_treeWorkingNodeId = -1;
                m_canvas->clearCanvas();
                m_inspectorDock->clear();
                m_partitionDock->clear();
                m_runner.setAlgorithm(nullptr);
                m_debuggerDock->setAlgorithmName(tr("None"));
                m_debuggerDock->setStepNumber(0);
                m_searchTree.clear();
                refreshSearchTreeDock();
                syncGroupSessionGraph(false);
            }
        }
    }

    void MainWindow::onGraphDeleteRequested(const QString &key)
    {
        deleteGraph(key.toStdString());
    }

    void MainWindow::onDeleteActiveGraph()
    {
        if (!m_activeGraphId.empty())
        {
            deleteGraph(m_activeGraphId);
        }
    }

    void MainWindow::createMenus()
    {
        auto *fileMenu = menuBar()->addMenu(tr("&File"));
        fileMenu->addAction(tr("E&xit"), QKeySequence::Quit, this, &QWidget::close);

        auto *editMenu = menuBar()->addMenu(tr("&Edit"));
        editMenu->addAction(tr("&Delete Active Graph"), QKeySequence::Delete, this, &MainWindow::onDeleteActiveGraph);
        editMenu->addAction(tr("Clear Canvas"), m_canvas, &GraphCanvas::clearCanvas);

        auto *viewMenu = menuBar()->addMenu(tr("&View"));
        viewMenu->addAction(tr("Zoom &In"), QKeySequence::ZoomIn, m_canvas, &GraphCanvas::zoomIn);
        viewMenu->addAction(tr("Zoom &Out"), QKeySequence::ZoomOut, m_canvas, &GraphCanvas::zoomOut);
        viewMenu->addAction(tr("&Reset Zoom (100%)"), QKeySequence(Qt::Key_0), m_canvas, &GraphCanvas::resetZoom);
        viewMenu->addAction(tr("&Fit Graph in View"), QKeySequence(Qt::Key_F), m_canvas, &GraphCanvas::fitGraphInView);
        viewMenu->addSeparator();
        viewMenu->addAction(m_explorerDock->toggleViewAction());
        viewMenu->addAction(m_inspectorDock->toggleViewAction());
        viewMenu->addAction(m_partitionDock->toggleViewAction());
        viewMenu->addAction(m_searchTreeDock->toggleViewAction());
        viewMenu->addAction(m_consoleDock->toggleViewAction());
        viewMenu->addAction(m_debuggerDock->toggleViewAction());
        viewMenu->addSeparator();
        m_actVarVertexSize = viewMenu->addAction(tr("Variable Vertex Sizes (by Degree)"));
        m_actVarVertexSize->setCheckable(true);
        connect(m_actVarVertexSize, &QAction::toggled, this, &MainWindow::onVariableVertexSizeToggled);

        auto *graphMenu = menuBar()->addMenu(tr("&Graph"));
        graphMenu->addAction(tr("Generate Path P_8"), this, [this]()
                             { setActiveGraph("p_8", "Path P8", Graph::Generators::makePath(8)); });
        graphMenu->addAction(tr("Generate Cycle C_8"), this, [this]()
                             { setActiveGraph("c_8", "Cycle C8", Graph::Generators::makeCycle(8)); });
        graphMenu->addAction(tr("Generate Petersen Graph"), this, [this]()
                             { setActiveGraph("petersen", "Petersen Graph", Graph::Generators::makePetersen()); });
        graphMenu->addAction(tr("Generate Johnson J(5, 2)"), this, [this]()
                             { setActiveGraph("j_5_2", "Johnson J(5, 2)", Graph::Generators::makeJohnson(5, 2)); });

        auto *workspaceMenu = menuBar()->addMenu(tr("&Workspace"));
        workspaceMenu->addAction(tr("Graph Algorithms Mode"), this, [this]()
                                 { if (m_comboWorkspaceMode) m_comboWorkspaceMode->setCurrentIndex(0); });
        workspaceMenu->addAction(tr("Algebra Laboratory Mode"), this, [this]()
                                 { if (m_comboWorkspaceMode) m_comboWorkspaceMode->setCurrentIndex(1); });

        auto *algoMenu = menuBar()->addMenu(tr("&Algorithms"));
        algoMenu->addAction(tr("Switch to 1-Dimensional Weisfeiler–Leman"), this, [this]()
                            { m_comboAlgorithmSelector->setCurrentIndex(0); });
        algoMenu->addAction(tr("Switch to 2-Dimensional Weisfeiler–Leman (Coherent Config)"), this, [this]()
                            { m_comboAlgorithmSelector->setCurrentIndex(1); });
        algoMenu->addSeparator();
        algoMenu->addAction(tr("Step Refinement"), Qt::Key_Space, this, &MainWindow::onAlgorithmStep);
        algoMenu->addAction(tr("Run to Equilibrium"), this, &MainWindow::onAlgorithmRun);
        algoMenu->addAction(tr("Reset Refinement"), QKeySequence(Qt::CTRL | Qt::Key_R), this, &MainWindow::onAlgorithmReset);
        algoMenu->addSeparator();
        algoMenu->addAction(tr("Reset Search Tree"), this, &MainWindow::onSearchTreeResetRequested);

        menuBar()->addMenu(tr("&Window"));

        auto *helpMenu = menuBar()->addMenu(tr("&Help"));
        helpMenu->addAction(tr("&About QuasiLab"), this, [this]()
                            { QMessageBox::about(this, tr("About QuasiLab"),
                                                 tr("<h2>QuasiLab 0.1.0</h2><p>Interactive Graph Isomorphism Research Laboratory.</p>")); });
    }

    void MainWindow::createToolBars()
    {
        auto *bar = addToolBar(tr("Main Toolbar"));
        bar->setObjectName("MainToolBar");
        bar->setMovable(false);

        // Workspace mode switches the visible layout: Graph Algorithms keeps
        // the original graph + WL tools, Algebra Laboratory shows graph +
        // Algebra. Underlying state is preserved across switches.
        auto *lblMode = new QLabel(tr(" Mode: "), this);
        bar->addWidget(lblMode);
        m_comboWorkspaceMode = new QComboBox(this);
        m_comboWorkspaceMode->setObjectName("WorkspaceModeCombo");
        m_comboWorkspaceMode->addItem(tr("Graph Algorithms"));
        m_comboWorkspaceMode->addItem(tr("Algebra Laboratory"));
        m_comboWorkspaceMode->setToolTip(tr(
            "Switch workspace layout.\n"
            "Graph Algorithms: graph canvas + WL/Inspector/Partition/Search Tree/Debugger tools; Algebra panel hidden.\n"
            "Algebra Laboratory: graph canvas + Algebra panel; WL-specific docks and algorithm controls hidden.\n"
            "Graph, group, generator, search-tree and exploration state is preserved."));
        connect(m_comboWorkspaceMode, &QComboBox::currentIndexChanged,
                this, &MainWindow::onWorkspaceModeChanged);
        bar->addWidget(m_comboWorkspaceMode);
        bar->addSeparator();

        // Zooming
        bar->addAction(tr("Zoom +"), m_canvas, &GraphCanvas::zoomIn);
        bar->addAction(tr("Zoom -"), m_canvas, &GraphCanvas::zoomOut);
        bar->addAction(tr("Fit (F)"), m_canvas, &GraphCanvas::fitGraphInView);

        // Algorithm Selector ComboBox in Toolbar (Graph Algorithms mode)
        QAction *sepBeforeAlgorithm = bar->addSeparator();
        m_algorithmToolbarActions.push_back(sepBeforeAlgorithm);

        m_labelAlgorithm = new QLabel(tr(" Algorithm: "), this);
        bar->addWidget(m_labelAlgorithm);

        m_comboAlgorithmSelector = new QComboBox(this);
        m_comboAlgorithmSelector->addItem(tr("1-WL (Vertex Coloring)"));
        m_comboAlgorithmSelector->addItem(tr("2-WL (Coherent Configuration)"));
        connect(m_comboAlgorithmSelector, &QComboBox::currentIndexChanged,
                this, &MainWindow::onAlgorithmTypeChanged);
        bar->addWidget(m_comboAlgorithmSelector);

        QAction *sepAfterAlgorithmCombo = bar->addSeparator();
        m_algorithmToolbarActions.push_back(sepAfterAlgorithmCombo);

        // Execution controls
        QAction *actRun = bar->addAction(tr("Run"), this, &MainWindow::onAlgorithmRun);
        QAction *actStep = bar->addAction(tr("Step"), this, &MainWindow::onAlgorithmStep);
        QAction *actPause = bar->addAction(tr("Pause"), this, &MainWindow::onAlgorithmPause);
        m_actReset = bar->addAction(tr("Reset (1-WL)"), this, &MainWindow::onAlgorithmReset);
        m_algorithmToolbarActions.push_back(actRun);
        m_algorithmToolbarActions.push_back(actStep);
        m_algorithmToolbarActions.push_back(actPause);
        m_algorithmToolbarActions.push_back(m_actReset);

        QAction *sepAfterAlgorithmControls = bar->addSeparator();
        m_algorithmToolbarActions.push_back(sepAfterAlgorithmControls);

        auto *actToolbarVarSize = bar->addAction(tr("Var Size"));
        actToolbarVarSize->setCheckable(true);
        actToolbarVarSize->setToolTip(tr("Toggle degree-scaled vertex sizes"));
        connect(actToolbarVarSize, &QAction::toggled, this, &MainWindow::onVariableVertexSizeToggled);
        // Keep the two checkable actions mirrored
        connect(m_actVarVertexSize, &QAction::toggled, actToolbarVarSize, &QAction::setChecked);
        connect(actToolbarVarSize, &QAction::toggled, m_actVarVertexSize, &QAction::setChecked);
    }

    void MainWindow::createStatusBar()
    {
        statusBar()->showMessage(tr("QuasiLab ready."));
    }

    void MainWindow::onVertexSelected(Graph::VertexId v)
    {
        const Graph::Graph *graph = displayedGraph();
        if (graph != nullptr)
            m_inspectorDock->inspectVertex(v, *graph, m_canvas->vertexClass(v));
        if (m_algebraPanel != nullptr)
            m_algebraPanel->selectPointFromGraph(v);
    }

    void MainWindow::onSelectionCleared()
    {
        m_inspectorDock->clear();
        if (m_algebraPanel != nullptr)
            m_algebraPanel->clearPointSelection();
    }

    void MainWindow::onExplorerGraphSelected(const QString &key)
    {
        if (key == "gen:petersen")
        {
            setActiveGraph("petersen", "Petersen Graph", Graph::Generators::makePetersen());
        }
        else if (key == "gen:j_5_2")
        {
            setActiveGraph("j_5_2", "Johnson J(5, 2)", Graph::Generators::makeJohnson(5, 2));
        }
        else if (key == "gen:j_6_3")
        {
            setActiveGraph("j_6_3", "Johnson J(6, 3)", Graph::Generators::makeJohnson(6, 3));
        }
        else
        {
            auto it = m_graphStore.find(key.toStdString());
            if (it != m_graphStore.end())
            {
                m_viewingTreeNode.reset();
                m_activeGraphId = key.toStdString();
                const auto nameIt = m_graphNames.find(m_activeGraphId);
                m_activeGraphName = (nameIt != m_graphNames.end()) ? nameIt->second : m_activeGraphId;
                m_canvas->renderGraph(it->second);
                setupAlgorithmForActiveGraph();
                resetSearchTree(false);
                syncGroupSessionGraph(true);
                applyAlgebraOverlay();
            }
        }
    }

    void MainWindow::onAlgorithmRun()
    {
        if (m_viewingTreeNode.has_value())
        {
            if (!m_treeWorkingActive || m_treeWorkingNodeId != *m_viewingTreeNode)
                initializeTreeWorkingRefinement();
            m_treeRunner.run();
            return;
        }
        m_runner.run();
    }

    void MainWindow::onAlgorithmStep()
    {
        if (m_viewingTreeNode.has_value())
        {
            if (!m_treeWorkingActive || m_treeWorkingNodeId != *m_viewingTreeNode)
                initializeTreeWorkingRefinement();
            m_treeRunner.step();
            return;
        }
        m_runner.step();
    }

    void MainWindow::onAlgorithmPause()
    {
        m_debuggerDock->logMessage(tr("[Runner] Paused."));
        m_consoleDock->appendOutput(tr("[Runner] Paused."));
    }

    void MainWindow::onAlgorithmReset()
    {
        if (m_viewingTreeNode.has_value())
        {
            initializeTreeWorkingRefinement();
            m_consoleDock->appendOutput(
                tr("[Tree] Refinement reset to individualized start of node #%1.")
                    .arg(*m_viewingTreeNode));
            statusBar()->showMessage(
                tr("Node #%1 refinement reset to individualized start.")
                    .arg(*m_viewingTreeNode),
                3000);
            return;
        }
        m_runner.reset();
        syncGroupSessionGraph(false);
        applyAlgebraOverlay();
    }

    void MainWindow::onWorkspaceModeChanged(int index)
    {
        if (index < 0)
            return;
        m_workspaceMode = (index == 0) ? WorkspaceMode::GraphAlgorithms
                                       : WorkspaceMode::AlgebraLaboratory;
        applyWorkspaceModeLayout();
        applyAlgebraOverlay();
        if (m_workspaceMode == WorkspaceMode::AlgebraLaboratory && m_algebraPanel != nullptr)
        {
            m_algebraPanel->setFocus();
            statusBar()->showMessage(tr("Active workspace: Algebra Laboratory (Graph + Algebra). WL and search-tree state preserved."), 3000);
        }
        else if (m_canvas != nullptr)
        {
            m_canvas->setFocus();
            statusBar()->showMessage(tr("Active workspace: Graph Algorithms (Graph + WL tools). Algebra state preserved."), 3000);
        }
    }

    void MainWindow::onAlgebraHighlightChanged()
    {
        applyAlgebraOverlay();
    }

    void MainWindow::onAlgebraMessage(const QString &message)
    {
        if (m_consoleDock != nullptr)
            m_consoleDock->appendOutput(tr("[Algebra] %1").arg(message));
        statusBar()->showMessage(message, 4000);
    }

    void MainWindow::onVariableVertexSizeToggled(bool checked)
    {
        m_canvas->setVariableVertexSize(checked);
        syncVariableVertexSizeUi(checked);
        statusBar()->showMessage(
            checked ? tr("Variable vertex sizes enabled.") : tr("Uniform vertex sizes enabled."),
            2000);
    }

    void MainWindow::syncVariableVertexSizeUi(bool checked)
    {
        for (QAction *act : findChildren<QAction *>())
        {
            if (act == m_actVarVertexSize || act->text() == tr("Var Size"))
            {
                QSignalBlocker blocker(act);
                act->setChecked(checked);
            }
        }
    }

} // namespace QuasiLab::UI