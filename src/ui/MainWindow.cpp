#include "quasilab/ui/MainWindow.h"
#include "quasilab/graph/Generators.h"
#include "quasilab/wl/WLAlgorithmAdapter.h"
#include "quasilab/wl/TwoWLAlgorithmAdapter.h"
#include "quasilab/io/GraphJson.h"
#include "quasilab/ui/canvas/GraphCanvas.h"
#include "quasilab/ui/panels/ExplorerDock.h"
#include "quasilab/ui/panels/InspectorDock.h"
#include "quasilab/ui/panels/PartitionDock.h"
#include "quasilab/ui/panels/ConsoleDock.h"
#include "quasilab/ui/panels/DebuggerDock.h"
#include "quasilab/groups/PermutationGroup.h"

#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QStatusBar>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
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

void MainWindow::setupUi()
{
    setDockNestingEnabled(true);
    setTabPosition(Qt::AllDockWidgetAreas, QTabWidget::South);

    m_canvas        = new GraphCanvas(this);
    setCentralWidget(m_canvas);

    m_explorerDock  = new ExplorerDock(this);
    m_inspectorDock = new InspectorDock(this);
    m_partitionDock = new PartitionDock(this);
    m_consoleDock   = new ConsoleDock(this);
    m_debuggerDock  = new DebuggerDock(this);

    addDockWidget(Qt::LeftDockWidgetArea, m_explorerDock);
    addDockWidget(Qt::RightDockWidgetArea, m_inspectorDock);
    addDockWidget(Qt::RightDockWidgetArea, m_partitionDock);
    addDockWidget(Qt::BottomDockWidgetArea, m_consoleDock);
    addDockWidget(Qt::BottomDockWidgetArea, m_debuggerDock);

    tabifyDockWidget(m_inspectorDock, m_partitionDock);
    m_inspectorDock->raise();

    tabifyDockWidget(m_consoleDock, m_debuggerDock);
    m_consoleDock->raise();

    connect(m_canvas, &GraphCanvas::vertexSelected, this, &MainWindow::onVertexSelected);
    connect(m_canvas, &GraphCanvas::selectionCleared, this, &MainWindow::onSelectionCleared);

    connect(m_explorerDock, &ExplorerDock::graphSelected, this, &MainWindow::onExplorerGraphSelected);
    connect(m_explorerDock, &ExplorerDock::graphDeleteRequested, this, &MainWindow::onGraphDeleteRequested);
    connect(m_consoleDock, &ConsoleDock::commandEntered, this, &MainWindow::onConsoleCommand);

    connect(m_debuggerDock, &DebuggerDock::runRequested, this, &MainWindow::onAlgorithmRun);
    connect(m_debuggerDock, &DebuggerDock::stepRequested, this, &MainWindow::onAlgorithmStep);
    connect(m_debuggerDock, &DebuggerDock::pauseRequested, this, &MainWindow::onAlgorithmPause);
    connect(m_debuggerDock, &DebuggerDock::resetRequested, this, &MainWindow::onAlgorithmReset);

    m_runner.setEventCallback([this](const Execution::AlgorithmEvent &ev)
    {
        QString msg = QString::fromStdString(ev.description);
        m_debuggerDock->setStepNumber(static_cast<int>(ev.stepIndex));
        m_debuggerDock->logMessage(msg);
        m_consoleDock->appendOutput(msg);

        updatePartitionDisplay();

        statusBar()->showMessage(msg, 2500);
    });

    createMenus();
    createToolBars();
    createStatusBar();

    setActiveGraph("p_8", "Path P8", Graph::Generators::makePath(8));
}

void MainWindow::updatePartitionDisplay()
{
    auto it = m_graphStore.find(m_activeGraphId);
    if (it == m_graphStore.end()) {
        m_partitionDock->clear();
        return;
    }

    const auto& graph = it->second;

    if (m_currentAlgoType == AlgorithmType::WL_1D) {
        // 1-WL: Neutral edges, vertex colors painted, dock shows vertex classes
        m_canvas->resetEdgeColors();
        m_canvas->updateColors(graph.colors());
        m_partitionDock->displayVertexPartition(graph.colors());
    } else if (m_currentAlgoType == AlgorithmType::WL_2D) {
        // 2-WL: Vertices colored by diagonal classes, edges colored by 2-WL relation classes
        auto* adapter = dynamic_cast<Algorithms::WL::TwoWLAlgorithmAdapter*>(m_runner.currentAlgorithm());
        if (adapter) {
            auto diagVerts = adapter->solver().diagonalVertexColors();
            auto edgeCols  = adapter->solver().edgeColors();
            m_canvas->updateColors(diagVerts);
            m_canvas->updateEdgeColors(edgeCols);
            m_partitionDock->displayTwoWLPartition(diagVerts, graph.edges(), edgeCols, adapter->solver().numPairClasses());
        }
    }
}

void MainWindow::setupAlgorithmForActiveGraph()
{
    auto it = m_graphStore.find(m_activeGraphId);
    if (it == m_graphStore.end()) return;

    if (m_currentAlgoType == AlgorithmType::WL_1D) {
        // Reset graph vertex colors back to 0 so 1-WL starts completely fresh
        it->second.setColors(std::vector<Graph::ColorId>(it->second.numVertices(), 0));
        m_runner.setAlgorithm(std::make_unique<Algorithms::WL::WLAlgorithmAdapter>(it->second));
        if (m_actReset) m_actReset->setText(tr("Reset (1-WL)"));
    } else {
        // 2-WL constructor automatically ignores vertex colors and starts from pure (0,1,2) relations
        m_runner.setAlgorithm(std::make_unique<Algorithms::WL::TwoWLAlgorithmAdapter>(it->second));
        if (m_actReset) m_actReset->setText(tr("Reset (2-WL)"));
    }

    m_debuggerDock->setAlgorithmName(QString::fromStdString(m_runner.algorithmName()));
    m_debuggerDock->setStepNumber(0);
    updatePartitionDisplay();
}

void MainWindow::onAlgorithmTypeChanged(int index)
{
    m_currentAlgoType = (index == 0) ? AlgorithmType::WL_1D : AlgorithmType::WL_2D;
    setupAlgorithmForActiveGraph();
    m_consoleDock->appendOutput(tr("[Mode Switch] Switched active algorithm to %1.")
        .arg(QString::fromStdString(m_runner.algorithmName())));
}

void MainWindow::setupCommands()
{
    using namespace Execution;

    m_dispatcher.registerCommand(
        "group", "group <help|demo|order|orbits>",
        "Experiment with permutation groups via Permutalib.",
        "Subcommands:\n"
        "  group help   - Shows available group commands\n"
        "  group demo   - Constructs S3 on {0,1,2} from (0 1) and (1 2)\n"
        "  group order  - Prints order of the current group\n"
        "  group orbits - Prints point orbits of the current group",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty() || ctx.args[0] == "help") {
                return CommandResult::ok(
                    "Usage: group <help|demo|order|orbits>\n"
                    "  demo   : Build S3 from (0 1) and (1 2)\n"
                    "  order  : Show group order\n"
                    "  orbits : Show point orbits"
                );
            }

            const std::string& sub = ctx.args[0];

            if (sub == "demo") {
                m_activeGroup = Groups::PermutationGroup::makeS3();
                const auto ord = m_activeGroup->orderString();
                const auto orbs = m_activeGroup->orbits();

                std::string orbText;
                for (std::size_t i = 0; i < orbs.size(); ++i) {
                    if (i > 0) orbText += ", ";
                    orbText += "{";
                    for (std::size_t j = 0; j < orbs[i].size(); ++j) {
                        if (j > 0) orbText += ", ";
                        orbText += std::to_string(orbs[i][j]);
                    }
                    orbText += "}";
                }

                return CommandResult::ok(std::format(
                    "S3 constructed (degree=3, order={}, orbits={})",
                    ord, orbText
                ));
            }

            if (!m_activeGroup.has_value()) {
                return CommandResult::error("No group active. Run 'group demo' first.");
            }

            if (sub == "order") {
                return CommandResult::ok(std::format("Order: {}", m_activeGroup->orderString()));
            }

            if (sub == "orbits") {
                const auto orbs = m_activeGroup->orbits();
                std::string out = std::format("Orbits (degree={}): ", m_activeGroup->degree());
                for (std::size_t i = 0; i < orbs.size(); ++i) {
                    if (i > 0) out += ", ";
                    out += "{";
                    for (std::size_t j = 0; j < orbs[i].size(); ++j) {
                        if (j > 0) out += ", ";
                        out += std::to_string(orbs[i][j]);
                    }
                    out += "}";
                }
                return CommandResult::ok(out);
            }

            return CommandResult::error(std::format("Unknown subcommand '{}'. Try 'group help'.", sub));
        }
    );

    m_dispatcher.registerCommand(
        "algo", "algo <1wl|2wl>",
        "Switches between 1-WL (vertex coloring) and 2-WL (coherent configuration).",
        "Parameters:\n  1wl : 1-Dimensional Weisfeiler-Leman\n  2wl : 2-Dimensional Weisfeiler-Leman",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) return CommandResult::error("Specify '1wl' or '2wl'.");
            std::string choice = ctx.args[0];
            if (choice == "1wl" || choice == "1") {
                m_comboAlgorithmSelector->setCurrentIndex(0);
                return CommandResult::ok("Active algorithm switched to 1-WL.");
            } else if (choice == "2wl" || choice == "2") {
                m_comboAlgorithmSelector->setCurrentIndex(1);
                return CommandResult::ok("Active algorithm switched to 2-WL.");
            }
            return CommandResult::error("Unknown mode. Choose '1wl' or '2wl'.");
        }
    );

    m_dispatcher.registerCommand(
        "info", "info",
        "Displays graph invariants for the active graph.",
        "Prints vertices count |V|, edge count |E|, regularity, and connectivity.",
        [this](const CommandContext&) -> CommandResult {
            auto it = m_graphStore.find(m_activeGraphId);
            if (it == m_graphStore.end()) return CommandResult::error("No active graph loaded.");
            const auto& g = it->second;
            return CommandResult::ok(std::format(
                "Graph [{}]: |V|={}, |E|={}, Regular={}, Connected={}",
                m_activeGraphId, g.numVertices(), g.numEdges(),
                g.isRegular() ? "Yes" : "No", g.isConnected() ? "Yes" : "No"
            ));
        }
    );

    m_dispatcher.registerCommand(
        "delete", "delete [id]",
        "Deletes a graph from memory and the Explorer.",
        "If [id] is omitted, deletes the currently active graph.",
        [this](const CommandContext& ctx) -> CommandResult {
            std::string target = ctx.args.empty() ? m_activeGraphId : ctx.args[0];
            if (target.empty() || !m_graphStore.contains(target)) {
                return CommandResult::error(std::format("Graph '{}' not found.", target));
            }
            deleteGraph(target);
            return CommandResult::ok(std::format("Deleted graph '{}'.", target));
        }
    );

    m_dispatcher.registerCommand(
        "cycle", "cycle <n>",
        "Generates a cycle graph C_n.",
        "Parameters:\n  n : Number of vertices (3 <= n <= 100).",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) return CommandResult::error("Missing parameter <n>.");
            int n = std::stoi(ctx.args[0]);
            if (n < 3 || n > 100) return CommandResult::error("n must be between 3 and 100.");
            setActiveGraph(std::format("c_{}", n), std::format("Cycle C_{}", n),
                           Graph::Generators::makeCycle(static_cast<std::size_t>(n)));
            return CommandResult::ok(std::format("Constructed Cycle C_{}.", n));
        }
    );

    m_dispatcher.registerCommand(
        "path", "path <n>",
        "Generates a path graph P_n.",
        "Parameters:\n  n : Number of vertices (2 <= n <= 100).",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) return CommandResult::error("Missing parameter <n>.");
            int n = std::stoi(ctx.args[0]);
            if (n < 2 || n > 100) return CommandResult::error("n must be between 2 and 100.");
            setActiveGraph(std::format("p_{}", n), std::format("Path P_{}", n),
                           Graph::Generators::makePath(static_cast<std::size_t>(n)));
            return CommandResult::ok(std::format("Constructed Path P_{}.", n));
        }
    );

    m_dispatcher.registerCommand(
        "clique", "clique <n>",
        "Generates a complete graph K_n.",
        "Parameters:\n  n : Number of vertices (2 <= n <= 50).",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) return CommandResult::error("Missing parameter <n>.");
            int n = std::stoi(ctx.args[0]);
            if (n < 2 || n > 50) return CommandResult::error("n must be between 2 and 50.");
            setActiveGraph(std::format("k_{}", n), std::format("Clique K_{}", n),
                           Graph::Generators::makeComplete(static_cast<std::size_t>(n)));
            return CommandResult::ok(std::format("Constructed Complete Graph K_{}.", n));
        }
    );

    m_dispatcher.registerCommand(
        "petersen", "petersen",
        "Generates the Petersen graph (10 vertices, 3-regular).",
        "Benchmark strongly regular graph srg(10, 3, 0, 1).",
        [this](const CommandContext&) -> CommandResult {
            setActiveGraph("petersen", "Petersen Graph", Graph::Generators::makePetersen());
            return CommandResult::ok("Constructed Petersen Graph (n=10, d=3).");
        }
    );

    m_dispatcher.registerCommand(
        "johnson", "johnson <n> <k>",
        "Generates the Johnson graph J(n, k).",
        "Vertices are k-element subsets of an n-element set.",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.size() < 2) return CommandResult::error("Usage: johnson <n> <k>");
            int n = std::stoi(ctx.args[0]);
            int k = std::stoi(ctx.args[1]);
            if (k < 1 || k > n) return CommandResult::error("Must satisfy 1 <= k <= n.");
            setActiveGraph(std::format("j_{}_{}", n, k), std::format("Johnson J({}, {})", n, k),
                           Graph::Generators::makeJohnson(static_cast<std::size_t>(n), static_cast<std::size_t>(k)));
            return CommandResult::ok(std::format("Constructed Johnson Graph J({}, {}).", n, k));
        }
    );

    m_dispatcher.registerCommand(
        "addgraph", "addgraph <name> <n> <u1,v1> [u2,v2 ...]",
        "Creates a custom graph on n vertices with specified edges.",
        "Example: addgraph bowtie 5 0,1 0,2 1,2 2,3 2,4 3,4",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.size() < 2) return CommandResult::error("Usage: addgraph <name> <n> <u1,v1> ...");
            const std::string& name = ctx.args[0];
            int n = std::stoi(ctx.args[1]);
            if (n <= 0 || n > 2000) return CommandResult::error("n must be between 1 and 2000.");
            Graph::Graph g(static_cast<std::size_t>(n));
            for (std::size_t i = 2; i < ctx.args.size(); ++i) {
                const auto& edgeStr = ctx.args[i];
                auto pos = edgeStr.find(',');
                if (pos == std::string::npos) return CommandResult::error("Invalid edge format. Expected u,v.");
                int u = std::stoi(edgeStr.substr(0, pos));
                int v = std::stoi(edgeStr.substr(pos + 1));
                if (u < 0 || u >= n || v < 0 || v >= n) return CommandResult::error("Edge out of bounds.");
                g.addEdge(static_cast<Graph::VertexId>(u), static_cast<Graph::VertexId>(v));
            }
            setActiveGraph(name, name, std::move(g));
            return CommandResult::ok(std::format("Graph '{}' created (|V|={}, |E|={}).", name, n, ctx.args.size() - 2));
        }
    );

    m_dispatcher.registerCommand(
        "load", "load <file_path>",
        "Loads a graph from a JSON file.",
        "Reads a graph definition file formatted as JSON.",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) return CommandResult::error("Missing <file_path>.");
            std::string path = ctx.args[0];
            std::string err;
            auto g = IO::GraphJson::loadFromFile(path, &err);
            if (!g) return CommandResult::error(std::format("Failed to load: {}", err));
            std::filesystem::path p(path);
            std::string stem = p.stem().string();
            setActiveGraph(stem, stem, std::move(*g));
            return CommandResult::ok(std::format("Loaded '{}' (|V|={}, |E|={}).", path, m_graphStore[stem].numVertices(), m_graphStore[stem].numEdges()));
        }
    );

    m_dispatcher.registerCommand(
        "save", "save <file_path>",
        "Saves the currently active graph to a JSON file.",
        "Writes JSON containing vertex count and edge list.",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) return CommandResult::error("Missing <file_path>.");
            auto it = m_graphStore.find(m_activeGraphId);
            if (it == m_graphStore.end()) return CommandResult::error("No active graph loaded.");
            std::string path = ctx.args[0];
            std::string err;
            if (!IO::GraphJson::saveToFile(it->second, path, &err)) {
                return CommandResult::error(std::format("Failed to save: {}", err));
            }
            return CommandResult::ok(std::format("Active graph '{}' saved to '{}'.", m_activeGraphId, path));
        }
    );

    m_dispatcher.registerCommand(
        "step", "step",
        "Advances the active algorithm (1-WL or 2-WL) by one iteration.",
        "Executes 1 step on the active partition.",
        [this](const CommandContext&) -> CommandResult {
            onAlgorithmStep();
            return CommandResult::ok();
        }
    );

    m_dispatcher.registerCommand(
        "run", "run",
        "Runs active algorithm to equilibrium.",
        "Refines until no new classes emerge.",
        [this](const CommandContext&) -> CommandResult {
            onAlgorithmRun();
            return CommandResult::ok();
        }
    );

    m_dispatcher.registerCommand(
        "reset", "reset",
        "Resets partition colors of active algorithm.",
        "Restores graph to initial atomic state.",
        [this](const CommandContext&) -> CommandResult {
            onAlgorithmReset();
            return CommandResult::ok("Algorithm partition reset.");
        }
    );

    m_dispatcher.registerCommand(
        "clear", "clear",
        "Clears the text in the mathematical console.",
        "Clears output history buffer.",
        [this](const CommandContext&) -> CommandResult {
            m_consoleDock->clearOutput();
            return CommandResult::ok();
        }
    );
}

void MainWindow::onConsoleCommand(const QString &cmd)
{
    auto res = m_dispatcher.dispatch(cmd.toStdString());
    if (!res.output.empty()) {
        m_consoleDock->appendOutput(QString::fromStdString(res.output));
    }
}

void MainWindow::setActiveGraph(const std::string &id, const std::string &name, Graph::Graph g)
{
    m_activeGraphId = id;
    m_graphStore[id] = std::move(g);
    const auto &current = m_graphStore[id];

    m_canvas->renderGraph(current);
    m_explorerDock->addLoadedGraph(QString::fromStdString(id), QString::fromStdString(name),
                                   current.numVertices(), current.numEdges());

    setupAlgorithmForActiveGraph();

    statusBar()->showMessage(tr("Active graph: %1 (|V|=%2, |E|=%3)")
                             .arg(QString::fromStdString(name))
                             .arg(current.numVertices())
                             .arg(current.numEdges()), 3000);
}

void MainWindow::deleteGraph(const std::string& id)
{
    auto it = m_graphStore.find(id);
    if (it == m_graphStore.end()) return;

    m_graphStore.erase(it);
    m_explorerDock->removeLoadedGraph(QString::fromStdString(id));

    if (m_activeGraphId == id) {
        if (!m_graphStore.empty()) {
            const auto& nextId = m_graphStore.begin()->first;
            m_activeGraphId = nextId;
            m_canvas->renderGraph(m_graphStore.begin()->second);
            setupAlgorithmForActiveGraph();
        } else {
            m_activeGraphId.clear();
            m_canvas->clearCanvas();
            m_inspectorDock->clear();
            m_partitionDock->clear();
            m_runner.setAlgorithm(nullptr);
            m_debuggerDock->setAlgorithmName(tr("None"));
            m_debuggerDock->setStepNumber(0);
        }
    }
}

void MainWindow::onGraphDeleteRequested(const QString& key)
{
    deleteGraph(key.toStdString());
}

void MainWindow::onDeleteActiveGraph()
{
    if (!m_activeGraphId.empty()) {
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
    viewMenu->addAction(m_consoleDock->toggleViewAction());
    viewMenu->addAction(m_debuggerDock->toggleViewAction());

    auto *graphMenu = menuBar()->addMenu(tr("&Graph"));
    graphMenu->addAction(tr("Generate Path P_8"), this, [this]() {
        setActiveGraph("p_8", "Path P8", Graph::Generators::makePath(8));
    });
    graphMenu->addAction(tr("Generate Cycle C_8"), this, [this]() {
        setActiveGraph("c_8", "Cycle C8", Graph::Generators::makeCycle(8));
    });
    graphMenu->addAction(tr("Generate Petersen Graph"), this, [this]() {
        setActiveGraph("petersen", "Petersen Graph", Graph::Generators::makePetersen());
    });
    graphMenu->addAction(tr("Generate Johnson J(5, 2)"), this, [this]() {
        setActiveGraph("j_5_2", "Johnson J(5, 2)", Graph::Generators::makeJohnson(5, 2));
    });

    auto *algoMenu = menuBar()->addMenu(tr("&Algorithms"));
    algoMenu->addAction(tr("Switch to 1-Dimensional Weisfeiler–Leman"), this, [this]() {
        m_comboAlgorithmSelector->setCurrentIndex(0);
    });
    algoMenu->addAction(tr("Switch to 2-Dimensional Weisfeiler–Leman (Coherent Config)"), this, [this]() {
        m_comboAlgorithmSelector->setCurrentIndex(1);
    });
    algoMenu->addSeparator();
    algoMenu->addAction(tr("Step Refinement"), Qt::Key_Space, this, &MainWindow::onAlgorithmStep);
    algoMenu->addAction(tr("Run to Equilibrium"), this, &MainWindow::onAlgorithmRun);
    algoMenu->addAction(tr("Reset Refinement"), QKeySequence(Qt::CTRL | Qt::Key_R), this, &MainWindow::onAlgorithmReset);

    menuBar()->addMenu(tr("&Window"));

    auto *helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(tr("&About QuasiLab"), this, [this]() {
        QMessageBox::about(this, tr("About QuasiLab"),
            tr("<h2>QuasiLab 0.1.0</h2><p>Interactive Graph Isomorphism Research Laboratory.</p>"));
    });
}

void MainWindow::createToolBars()
{
    auto *bar = addToolBar(tr("Main Toolbar"));
    bar->setObjectName("MainToolBar");
    bar->setMovable(false);

    // Zooming
    bar->addAction(tr("Zoom +"), m_canvas, &GraphCanvas::zoomIn);
    bar->addAction(tr("Zoom -"), m_canvas, &GraphCanvas::zoomOut);
    bar->addAction(tr("Fit (F)"), m_canvas, &GraphCanvas::fitGraphInView);
    bar->addSeparator();

    // Algorithm Selector ComboBox in Toolbar
    auto* lblAlgo = new QLabel(tr(" Algorithm: "), this);
    bar->addWidget(lblAlgo);

    m_comboAlgorithmSelector = new QComboBox(this);
    m_comboAlgorithmSelector->addItem(tr("1-WL (Vertex Coloring)"));
    m_comboAlgorithmSelector->addItem(tr("2-WL (Coherent Configuration)"));
    connect(m_comboAlgorithmSelector, &QComboBox::currentIndexChanged,
            this, &MainWindow::onAlgorithmTypeChanged);
    bar->addWidget(m_comboAlgorithmSelector);
    bar->addSeparator();

    // Execution controls
    bar->addAction(tr("Run"), this, &MainWindow::onAlgorithmRun);
    bar->addAction(tr("Step"), this, &MainWindow::onAlgorithmStep);
    bar->addAction(tr("Pause"), this, &MainWindow::onAlgorithmPause);
    m_actReset = bar->addAction(tr("Reset (1-WL)"), this, &MainWindow::onAlgorithmReset);
}

void MainWindow::createStatusBar()
{
    statusBar()->showMessage(tr("QuasiLab ready."));
}

void MainWindow::onVertexSelected(Graph::VertexId v)
{
    auto it = m_graphStore.find(m_activeGraphId);
    if (it != m_graphStore.end()) {
        m_inspectorDock->inspectVertex(v, it->second);
    }
}

void MainWindow::onSelectionCleared()
{
    m_inspectorDock->clear();
}

void MainWindow::onExplorerGraphSelected(const QString &key)
{
    if (key == "gen:petersen") {
        setActiveGraph("petersen", "Petersen Graph", Graph::Generators::makePetersen());
    } else if (key == "gen:j_5_2") {
        setActiveGraph("j_5_2", "Johnson J(5, 2)", Graph::Generators::makeJohnson(5, 2));
    } else if (key == "gen:j_6_3") {
        setActiveGraph("j_6_3", "Johnson J(6, 3)", Graph::Generators::makeJohnson(6, 3));
    } else {
        auto it = m_graphStore.find(key.toStdString());
        if (it != m_graphStore.end()) {
            m_activeGraphId = key.toStdString();
            m_canvas->renderGraph(it->second);
            setupAlgorithmForActiveGraph();
        }
    }
}

void MainWindow::onAlgorithmRun()
{
    m_runner.run();
}

void MainWindow::onAlgorithmStep()
{
    m_runner.step();
}

void MainWindow::onAlgorithmPause()
{
    m_debuggerDock->logMessage(tr("[Runner] Paused."));
    m_consoleDock->appendOutput(tr("[Runner] Paused."));
}

void MainWindow::onAlgorithmReset()
{
    m_runner.reset();
}

} // namespace QuasiLab::UI