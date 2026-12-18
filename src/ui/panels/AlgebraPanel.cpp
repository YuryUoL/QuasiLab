#include "quasilab/ui/panels/AlgebraPanel.h"

#include "quasilab/ui/ColorPalette.h"

#include <QColor>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <format>
#include <string>

namespace QuasiLab::UI
{

namespace
{

using Groups::GeneratorRecord;
using Groups::GroupSession;
using Groups::Image;
using Groups::Point;

QString qs(const std::string& text)
{
    return QString::fromStdString(text);
}

QString formatPointList(const std::vector<Point>& points)
{
    QStringList parts;
    for (const Point point : points)
        parts << QString::number(point);
    return parts.join(QStringLiteral(", "));
}

QString formatOrbitsQ(const std::vector<std::vector<Point>>& orbits)
{
    QStringList chunks;
    for (const auto& orbit : orbits) {
        chunks << QStringLiteral("{%1}").arg(formatPointList(orbit));
    }
    return chunks.join(QStringLiteral(", "));
}

QIcon orbitSwatch(Graph::ColorId id)
{
    QPixmap pixmap(14, 14);
    pixmap.fill(orbitColor(id));
    return QIcon(pixmap);
}

QString generatorStatusText(const GroupSession& session, const GeneratorRecord& record)
{
    if (!session.activeGraph().hasGraph()) {
        if (record.origin.graphId.empty())
            return QStringLiteral("unverified abstract generator (no active graph)");
        return QStringLiteral("previously verified for [%1]; no active graph")
            .arg(qs(record.origin.graphId));
    }
    if (session.isGeneratorVerifiedForActiveGraph(record)) {
        return QStringLiteral("verified automorphism of active graph '%1' [%2]")
            .arg(qs(session.activeGraph().name), qs(session.activeGraph().id));
    }
    if (!record.origin.graphId.empty()) {
        return QStringLiteral("unverified for active graph (verified for previous graph [%1]; invalidated)")
            .arg(qs(record.origin.graphId));
    }
    return QStringLiteral("unverified for active graph '%1' [%2]")
        .arg(qs(session.activeGraph().name), qs(session.activeGraph().id));
}

std::vector<Point> flip(const std::vector<std::vector<Point>>& orbits, Point point)
{
    for (const auto& orbit : orbits) {
        if (std::find(orbit.begin(), orbit.end(), point) != orbit.end())
            return orbit;
    }
    return {};
}

struct UpdatingGuard
{
    bool& flag;
    bool previous;
    explicit UpdatingGuard(bool& f)
        : flag(f), previous(f)
    {
        flag = true;
    }
    ~UpdatingGuard() { flag = previous; }
};

} // namespace

AlgebraPanel::AlgebraPanel(GroupSession* session, QWidget* parent)
    : QWidget(parent)
    , m_session(session)
{
    setObjectName("AlgebraPanel");
    setMinimumWidth(330);
    setupUi();
    refreshFromSession();
}

void AlgebraPanel::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(4);

    m_activeGraphLabel = new QLabel(this);
    m_activeGraphLabel->setObjectName("AlgebraActiveGraphLabel");
    m_activeGraphLabel->setWordWrap(true);
    root->addWidget(m_activeGraphLabel);

    auto* constructionBox = new QGroupBox(tr("Group Construction"), this);
    setupConstructionSection(constructionBox);
    root->addWidget(constructionBox);

    auto* overviewBox = new QGroupBox(tr("Group Overview"), this);
    setupOverviewSection(overviewBox);
    root->addWidget(overviewBox);

    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName("AlgebraTabs");
    setupGeneratorsTab();
    setupOrbitsTab();
    setupStabilizerTab();
    setupBsgsTab();
    root->addWidget(m_tabs, 1);
}

void AlgebraPanel::setupConstructionSection(QWidget* parent)
{
    auto* grid = new QGridLayout(parent);
    grid->setContentsMargins(6, 6, 6, 6);
    grid->setSpacing(4);

    auto* degreeLabel = new QLabel(tr("Degree"), parent);
    degreeLabel->setToolTip(tr("Number of points n in {0, ..., n-1} for the next group."));
    m_degreeSpin = new QSpinBox(parent);
    m_degreeSpin->setObjectName("AlgebraDegreeSpin");
    m_degreeSpin->setRange(0, 4096);
    m_degreeSpin->setValue(8);
    m_degreeSpin->setToolTip(tr("Degree n of the point set {0,...,n-1}. Defaults to the active graph vertex count."));

    auto* nameLabel = new QLabel(tr("Name"), parent);
    nameLabel->setToolTip(tr("Display name for the group."));
    m_nameEdit = new QLineEdit(parent);
    m_nameEdit->setObjectName("AlgebraGroupNameEdit");
    m_nameEdit->setPlaceholderText(tr("G"));
    m_nameEdit->setMaximumWidth(90);
    m_nameEdit->setToolTip(tr("Optional name for the group; defaults to 'G'."));

    m_createButton = new QPushButton(tr("Create"), parent);
    m_createButton->setObjectName("AlgebraCreateGroupButton");
    m_createButton->setToolTip(tr(
        "Create a trivial permutation group on {0,...,degree-1}.\n"
        "When an active graph has the same degree, the trivial subgroup is marked verified for it;\n"
        "later graph changes invalidate that graph-specific verification."));
    connect(m_createButton, &QPushButton::clicked, this, &AlgebraPanel::onCreateGroupClicked);

    grid->addWidget(degreeLabel, 0, 0);
    grid->addWidget(m_degreeSpin, 0, 1);
    grid->addWidget(nameLabel, 0, 2);
    grid->addWidget(m_nameEdit, 0, 3);
    grid->addWidget(m_createButton, 0, 4);

    auto* cycleLabel = new QLabel(tr("Cycle"), parent);
    cycleLabel->setToolTip(tr("Cycle notation for a generator."));
    m_cycleEdit = new QLineEdit(parent);
    m_cycleEdit->setObjectName("AlgebraCycleEdit");
    m_cycleEdit->setPlaceholderText(tr("(0 1 2)(3 4)"));
    m_cycleEdit->setToolTip(tr(
        "Disjoint cycle notation, e.g. (0 1 2)(3 4).\n"
        "Identity: (), id, identity, or empty. Fixed points are omitted and implied.\n"
        "Indices must be in [0, degree); entries in a cycle must be distinct and cycles disjoint.\n"
        "Convention: permutations act on the right; (p*q)(x) = q(p(x)), matching Permutalib.\n"
        "When an active graph exists, insertion is checked as an exact color/degree/adjacency automorphism."));

    m_addGeneratorButton = new QPushButton(tr("Add Generator"), parent);
    m_addGeneratorButton->setObjectName("AlgebraAddGeneratorButton");
    m_addGeneratorButton->setToolTip(tr(
        "Transactionally add a generator.\n"
        "Reports: invalid permutation, not a graph automorphism, accepted enlarging subgroup,\n"
        "or accepted redundant generator (membership tested via Permutalib, never enumeration)."));
    connect(m_addGeneratorButton, &QPushButton::clicked, this, &AlgebraPanel::onAddGeneratorClicked);
    connect(m_cycleEdit, &QLineEdit::returnPressed, this, &AlgebraPanel::onAddGeneratorClicked);

    grid->addWidget(cycleLabel, 1, 0);
    grid->addWidget(m_cycleEdit, 1, 1, 1, 3);
    grid->addWidget(m_addGeneratorButton, 1, 4);

    m_setupStatus = new QLabel(parent);
    m_setupStatus->setObjectName("AlgebraSetupStatus");
    m_setupStatus->setWordWrap(true);
    m_setupStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    grid->addWidget(m_setupStatus, 2, 0, 1, 5);

    grid->setColumnStretch(1, 1);
}

void AlgebraPanel::setupOverviewSection(QWidget* parent)
{
    auto* grid = new QGridLayout(parent);
    grid->setContentsMargins(6, 6, 6, 6);
    grid->setSpacing(3);

    auto makeValue = [parent]()
    {
        auto* label = new QLabel(QStringLiteral("—"), parent);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return label;
    };

    m_overviewName = makeValue();
    m_overviewName->setObjectName("AlgebraOverviewName");
    m_overviewDegree = makeValue();
    m_overviewDegree->setObjectName("AlgebraOverviewDegree");
    m_overviewGenerators = makeValue();
    m_overviewGenerators->setObjectName("AlgebraOverviewGenerators");
    m_overviewOrder = makeValue();
    m_overviewOrder->setObjectName("AlgebraOverviewOrder");
    m_overviewOrbits = makeValue();
    m_overviewOrbits->setObjectName("AlgebraOverviewOrbits");
    m_overviewTrivial = makeValue();
    m_overviewTrivial->setObjectName("AlgebraOverviewTrivial");
    m_overviewManualBase = makeValue();
    m_overviewManualBase->setObjectName("AlgebraOverviewManualBase");
    m_verificationLabel = makeValue();
    m_verificationLabel->setObjectName("AlgebraVerificationLabel");
    m_verificationNote = new QLabel(tr("Verification is only ever a subgroup claim — never asserted to be the full automorphism group."), parent);
    m_verificationNote->setWordWrap(true);
    m_verificationNote->setStyleSheet(QStringLiteral("color: #5a6673; font-size: 8pt;"));
    m_verificationNote->setToolTip(tr("Group verification tracks whether the generators are verified automorphisms of the active graph. It never enumerates or claims the full Aut(G)."));

    auto addKey = [parent, grid](const QString& text, int row, int col)
    {
        auto* label = new QLabel(text, parent);
        label->setStyleSheet(QStringLiteral("font-weight: bold;"));
        grid->addWidget(label, row, col);
    };

    addKey(tr("Name"), 0, 0);
    grid->addWidget(m_overviewName, 0, 1);
    addKey(tr("Degree"), 0, 2);
    grid->addWidget(m_overviewDegree, 0, 3);

    addKey(tr("Generators"), 1, 0);
    grid->addWidget(m_overviewGenerators, 1, 1);
    addKey(tr("Order"), 1, 2);
    grid->addWidget(m_overviewOrder, 1, 3);

    addKey(tr("Orbits"), 2, 0);
    grid->addWidget(m_overviewOrbits, 2, 1);
    addKey(tr("Trivial"), 2, 2);
    grid->addWidget(m_overviewTrivial, 2, 3);

    addKey(tr("Manual base"), 3, 0);
    grid->addWidget(m_overviewManualBase, 3, 1, 1, 3);

    addKey(tr("Graph verification"), 4, 0);
    grid->addWidget(m_verificationLabel, 4, 1, 1, 3);
    grid->addWidget(m_verificationNote, 5, 0, 1, 4);

    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
}

void AlgebraPanel::setupGeneratorsTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    auto* note = new QLabel(tr("Original generators in insertion order with provenance. Select a row to highlight its action on the graph."), page);
    note->setWordWrap(true);
    note->setToolTip(tr("Generators are stored in original insertion order; Permutalib's strong generators are separate backend data. Redundant generators remain listed with their provenance."));
    layout->addWidget(note);

    m_generatorsTable = new QTableWidget(page);
    m_generatorsTable->setObjectName("AlgebraGeneratorsTable");
    m_generatorsTable->setColumnCount(4);
    m_generatorsTable->setHorizontalHeaderLabels({tr("#"), tr("Cycle notation"), tr("Moved / fixed"), tr("Origin / status")});
    m_generatorsTable->verticalHeader()->setVisible(false);
    m_generatorsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_generatorsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_generatorsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_generatorsTable->setAlternatingRowColors(true);
    m_generatorsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_generatorsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_generatorsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_generatorsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_generatorsTable->setToolTip(tr("Click a row to inspect the permutation mapping and highlight moved points (domain orange, image purple) on the graph."));
    connect(m_generatorsTable, &QTableWidget::itemSelectionChanged, this, &AlgebraPanel::onGeneratorSelectionChanged);
    layout->addWidget(m_generatorsTable, 1);

    auto* mappingTitle = new QLabel(tr("Mapping display (right action: (p*q)(x) = q(p(x)))"), page);
    mappingTitle->setStyleSheet(QStringLiteral("font-size: 8pt; color: #4a5560;"));
    layout->addWidget(mappingTitle);

    m_mappingDisplay = new QPlainTextEdit(page);
    m_mappingDisplay->setObjectName("AlgebraMappingDisplay");
    m_mappingDisplay->setReadOnly(true);
    m_mappingDisplay->setMaximumHeight(150);
    QFont mono(QStringLiteral("Monospace"));
    mono.setStyleHint(QFont::TypeWriter);
    mono.setPointSize(9);
    m_mappingDisplay->setFont(mono);
    m_mappingDisplay->setToolTip(tr("Shows v -> g(v) for the selected generator, including the selected point action when applicable."));
    layout->addWidget(m_mappingDisplay);

    m_tabs->addTab(page, tr("Generators"));
}

void AlgebraPanel::setupOrbitsTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    auto* note = new QLabel(tr("Permutalib orbits of the group action. Orbit colours are shared with graph highlighting."), page);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto* row = new QHBoxLayout();
    row->setSpacing(4);

    m_orbitsList = new QListWidget(page);
    m_orbitsList->setObjectName("AlgebraOrbitsList");
    m_orbitsList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_orbitsList->setToolTip(tr("Click an orbit to highlight all its vertices on the graph with the same orbit colour."));
    connect(m_orbitsList, &QListWidget::itemSelectionChanged, this, &AlgebraPanel::onOrbitSelectionChanged);
    row->addWidget(m_orbitsList, 1);

    auto* pointColumn = new QVBoxLayout();
    pointColumn->setSpacing(2);
    auto* pointTitle = new QLabel(tr("Points"), page);
    pointTitle->setStyleSheet(QStringLiteral("font-weight: bold;"));
    pointColumn->addWidget(pointTitle);
    m_orbitPointsList = new QListWidget(page);
    m_orbitPointsList->setObjectName("AlgebraOrbitPointsList");
    m_orbitPointsList->setMaximumWidth(150);
    m_orbitPointsList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_orbitPointsList->setToolTip(tr("Click a point to select it in the graph, orbit explorer and stabilizer preview."));
    connect(m_orbitPointsList, &QListWidget::itemSelectionChanged, this, &AlgebraPanel::onOrbitPointSelectionChanged);
    pointColumn->addWidget(m_orbitPointsList, 1);
    row->addLayout(pointColumn);

    layout->addLayout(row, 1);

    m_orbitInfoLabel = new QLabel(page);
    m_orbitInfoLabel->setObjectName("AlgebraOrbitInfoLabel");
    m_orbitInfoLabel->setWordWrap(true);
    m_orbitInfoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_orbitInfoLabel);

    m_tabs->addTab(page, tr("Orbits"));
}

void AlgebraPanel::setupStabilizerTab()
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* content = new QWidget(scroll);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(5);

    auto* stabilizerBox = new QGroupBox(tr("Point Stabilizer Explorer"), content);
    auto* grid = new QGridLayout(stabilizerBox);
    grid->setContentsMargins(6, 6, 6, 6);
    grid->setSpacing(3);

    auto* pointLabel = new QLabel(tr("Point"), stabilizerBox);
    pointLabel->setStyleSheet(QStringLiteral("font-weight: bold;"));
    pointLabel->setToolTip(tr("Selected algebra point; synced with graph vertex selection and orbit point selection."));
    m_pointSpin = new QSpinBox(stabilizerBox);
    m_pointSpin->setObjectName("AlgebraPointSpin");
    m_pointSpin->setRange(0, 0);
    m_pointSpin->setToolTip(tr("Select a point to inspect Stab_G(point). Graph vertex selection updates this point."));
    connect(m_pointSpin, qOverload<int>(&QSpinBox::valueChanged), this, &AlgebraPanel::onPointSpinChanged);

    m_addBaseButton = new QPushButton(tr("Add to Manual Base"), stabilizerBox);
    m_addBaseButton->setObjectName("AlgebraAddBaseButton");
    m_addBaseButton->setToolTip(tr("Append the selected point as the next user-selected base point and recompute the manual stabilizer chain."));
    connect(m_addBaseButton, &QPushButton::clicked, this, &AlgebraPanel::onAddBasePointClicked);

    grid->addWidget(pointLabel, 0, 0);
    grid->addWidget(m_pointSpin, 0, 1);
    grid->addWidget(m_addBaseButton, 0, 2);

    auto makeValue = [stabilizerBox]()
    {
        auto* label = new QLabel(QStringLiteral("—"), stabilizerBox);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return label;
    };
    m_stabilizerOrderLabel = makeValue();
    m_stabilizerOrbitLabel = makeValue();
    m_stabilizerSizeLabel = makeValue();
    m_stabilizerIdentityLabel = makeValue();
    m_stabilizerTrivialLabel = makeValue();
    m_stabilizerOrbitsLabel = makeValue();
    m_stabilizerOrbitsLabel->setObjectName("AlgebraStabilizerOrbits");

    auto addRow = [stabilizerBox, grid](const QString& key, QWidget* value, int row)
    {
        auto* label = new QLabel(key, stabilizerBox);
        label->setStyleSheet(QStringLiteral("font-weight: bold;"));
        grid->addWidget(label, row, 0);
        grid->addWidget(value, row, 1, 1, 2);
    };
    addRow(tr("|G|"), m_stabilizerOrderLabel, 1);
    addRow(tr("Orbit of point"), m_stabilizerOrbitLabel, 2);
    addRow(tr("|Stab_G(point)|"), m_stabilizerSizeLabel, 3);
    addRow(tr("Orbit–Stabilizer"), m_stabilizerIdentityLabel, 4);
    addRow(tr("Stabilizer trivial"), m_stabilizerTrivialLabel, 5);
    addRow(tr("Stabilizer orbits"), m_stabilizerOrbitsLabel, 6);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(2, 1);

    auto* stabilizerHint = new QLabel(tr("Selecting a point on the graph or in Orbits updates this preview. The manual base is user-selected and distinct from Permutalib's BSGS base."), stabilizerBox);
    stabilizerHint->setWordWrap(true);
    stabilizerHint->setStyleSheet(QStringLiteral("color: #5a6673; font-size: 8pt;"));
    grid->addWidget(stabilizerHint, 7, 0, 1, 3);

    layout->addWidget(stabilizerBox);

    auto* manualBox = new QGroupBox(tr("Manual Stabilizer Chain"), content);
    auto* manualLayout = new QVBoxLayout(manualBox);
    manualLayout->setContentsMargins(6, 6, 6, 6);
    manualLayout->setSpacing(4);

    m_manualBaseLabel = new QLabel(manualBox);
    m_manualBaseLabel->setObjectName("AlgebraManualBaseLabel");
    m_manualBaseLabel->setWordWrap(true);
    m_manualBaseLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    manualLayout->addWidget(m_manualBaseLabel);

    m_manualBaseStatusLabel = new QLabel(manualBox);
    m_manualBaseStatusLabel->setObjectName("AlgebraManualBaseStatus");
    m_manualBaseStatusLabel->setWordWrap(true);
    m_manualBaseStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    manualLayout->addWidget(m_manualBaseStatusLabel);

    m_manualChainTable = new QTableWidget(manualBox);
    m_manualChainTable->setObjectName("AlgebraManualChainTable");
    m_manualChainTable->setColumnCount(5);
    m_manualChainTable->setHorizontalHeaderLabels({tr("Level"), tr("Base pt"), tr("Order"), tr("Orbits"), tr("Orbit–Stabilizer")});
    m_manualChainTable->verticalHeader()->setVisible(false);
    m_manualChainTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_manualChainTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_manualChainTable->setAlternatingRowColors(true);
    m_manualChainTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_manualChainTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_manualChainTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_manualChainTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_manualChainTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_manualChainTable->setMinimumHeight(110);
    m_manualChainTable->setToolTip(tr("Each row is one level of the manual chain. Orbit–Stabilizer verifies |G_i| = |Orb(b_i)| * |G_{i+1}| exactly with arbitrary precision."));
    manualLayout->addWidget(m_manualChainTable);

    auto* buttons = new QHBoxLayout();
    buttons->setSpacing(4);
    m_undoBaseButton = new QPushButton(tr("Undo Last"), manualBox);
    m_undoBaseButton->setObjectName("AlgebraUndoBaseButton");
    m_undoBaseButton->setToolTip(tr("Remove the last user-selected base point and rebuild the manual chain."));
    connect(m_undoBaseButton, &QPushButton::clicked, this, &AlgebraPanel::onUndoBasePointClicked);
    m_clearBaseButton = new QPushButton(tr("Clear Base"), manualBox);
    m_clearBaseButton->setObjectName("AlgebraClearBaseButton");
    m_clearBaseButton->setToolTip(tr("Clear the user-selected manual base (does not change the group or Permutalib BSGS)."));
    connect(m_clearBaseButton, &QPushButton::clicked, this, &AlgebraPanel::onClearBaseClicked);
    buttons->addWidget(m_undoBaseButton);
    buttons->addWidget(m_clearBaseButton);
    buttons->addStretch(1);
    manualLayout->addLayout(buttons);

    auto* manualNote = new QLabel(tr("Manual base is user-selected and independent of Permutalib's automatic BSGS base (inspect it in the BSGS tab)."), manualBox);
    manualNote->setWordWrap(true);
    manualNote->setStyleSheet(QStringLiteral("color: #5a6673; font-size: 8pt;"));
    manualLayout->addWidget(manualNote);
    layout->addWidget(manualBox);
    layout->addStretch(1);

    scroll->setWidget(content);
    m_tabs->addTab(scroll, tr("Stabilizer && Base"));
}

void AlgebraPanel::setupBsgsTab()
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* content = new QWidget(scroll);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    auto* note = new QLabel(tr("Automatic BSGS data exposed by Permutalib's stabilizer chain. Its base may differ from the user-selected manual base."), content);
    note->setWordWrap(true);
    note->setToolTip(tr("Only data actually exposed by Permutalib is shown: chain base points, level orbits, level labels/strong generators, and exact level orders."));
    layout->addWidget(note);

    auto makeValue = [content]()
    {
        auto* label = new QLabel(QStringLiteral("—"), content);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return label;
    };
    m_bsgsSummaryLabel = makeValue();
    m_bsgsSummaryLabel->setObjectName("AlgebraBsgsSummary");
    m_bsgsBaseLabel = makeValue();
    m_bsgsBaseLabel->setObjectName("AlgebraBsgsBase");
    m_bsgsStrongLabel = makeValue();
    m_bsgsStrongLabel->setObjectName("AlgebraBsgsStrongGenerators");

    layout->addWidget(m_bsgsSummaryLabel);
    layout->addWidget(m_bsgsBaseLabel);
    layout->addWidget(m_bsgsStrongLabel);

    m_bsgsTable = new QTableWidget(content);
    m_bsgsTable->setObjectName("AlgebraBsgsTable");
    m_bsgsTable->setColumnCount(6);
    m_bsgsTable->setHorizontalHeaderLabels({tr("Level"), tr("Base pt"), tr("Orbit"), tr("Size"), tr("Level order"), tr("Level strong gens")});
    m_bsgsTable->verticalHeader()->setVisible(false);
    m_bsgsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_bsgsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_bsgsTable->setAlternatingRowColors(true);
    for (int col = 0; col < 4; ++col)
        m_bsgsTable->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    m_bsgsTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_bsgsTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    m_bsgsTable->setMinimumHeight(150);
    m_bsgsTable->setToolTip(tr("Level order is the product of orbit sizes from this level downward, equal to the order of the corresponding stabilizer in the Permutalib chain."));
    layout->addWidget(m_bsgsTable, 1);

    m_bsgsCheckLabel = makeValue();
    m_bsgsCheckLabel->setObjectName("AlgebraBsgsCheck");
    layout->addWidget(m_bsgsCheckLabel);

    scroll->setWidget(content);
    m_tabs->addTab(scroll, tr("BSGS"));
}

void AlgebraPanel::refreshFromSession()
{
    if (m_session == nullptr)
        return;

    UpdatingGuard guard(m_updating);
    refreshHeader();

    if (!m_session->hasGroup()) {
        m_selectedPoint.reset();
        m_selectedOrbitIndex.reset();
        m_selectedGeneratorIndex.reset();

        m_cycleEdit->setEnabled(false);
        m_addGeneratorButton->setEnabled(false);
        m_tabs->setEnabled(false);

        m_overviewName->setText(QStringLiteral("—"));
        m_overviewDegree->setText(QStringLiteral("—"));
        m_overviewGenerators->setText(QStringLiteral("—"));
        m_overviewOrder->setText(QStringLiteral("—"));
        m_overviewOrbits->setText(QStringLiteral("—"));
        m_overviewTrivial->setText(QStringLiteral("—"));
        m_overviewManualBase->setText(QStringLiteral("—"));
        m_verificationLabel->setText(tr("No group active. Create a trivial group to begin."));
        m_verificationLabel->setStyleSheet(QStringLiteral("color: #4a5560;"));

        {
            QSignalBlocker blocker(m_generatorsTable);
            m_generatorsTable->clearContents();
            m_generatorsTable->setRowCount(0);
        }
        m_mappingDisplay->setPlainText(tr("No group active. Create a group on the left/top to inspect generators."));
        {
            QSignalBlocker blockOrbits(m_orbitsList);
            QSignalBlocker blockPoints(m_orbitPointsList);
            m_orbitsList->clear();
            m_orbitPointsList->clear();
        }
        m_orbitInfoLabel->setText(tr("No group active."));
        {
            QSignalBlocker blockSpin(m_pointSpin);
            m_pointSpin->setRange(0, 0);
            m_pointSpin->setValue(0);
            m_pointSpin->setEnabled(false);
        }
        m_addBaseButton->setEnabled(false);
        m_stabilizerOrderLabel->setText(QStringLiteral("—"));
        m_stabilizerOrbitLabel->setText(QStringLiteral("—"));
        m_stabilizerSizeLabel->setText(QStringLiteral("—"));
        m_stabilizerIdentityLabel->setText(QStringLiteral("—"));
        m_stabilizerTrivialLabel->setText(QStringLiteral("—"));
        m_stabilizerOrbitsLabel->setText(QStringLiteral("—"));
        m_manualBaseLabel->setText(tr("Manual base: []"));
        m_manualBaseStatusLabel->setText(tr("No group active."));
        m_manualBaseStatusLabel->setStyleSheet(QString{});
        {
            QSignalBlocker blocker(m_manualChainTable);
            m_manualChainTable->clearContents();
            m_manualChainTable->setRowCount(0);
        }
        m_undoBaseButton->setEnabled(false);
        m_clearBaseButton->setEnabled(false);
        m_bsgsSummaryLabel->setText(tr("No group active."));
        m_bsgsBaseLabel->setText(QStringLiteral("—"));
        m_bsgsStrongLabel->setText(QStringLiteral("—"));
        {
            QSignalBlocker blocker(m_bsgsTable);
            m_bsgsTable->clearContents();
            m_bsgsTable->setRowCount(0);
        }
        m_bsgsCheckLabel->setText(QStringLiteral("—"));
        emit highlightChanged();
        return;
    }

    const auto& group = m_session->group();
    const std::size_t degree = group.degree();
    const auto records = group.originalGenerators();
    const auto orbits = group.orbits();

    if (m_selectedPoint.has_value() && static_cast<std::size_t>(*m_selectedPoint) >= degree)
        m_selectedPoint.reset();
    if (m_selectedGeneratorIndex.has_value() && *m_selectedGeneratorIndex >= records.size())
        m_selectedGeneratorIndex.reset();
    if (m_selectedOrbitIndex.has_value() && *m_selectedOrbitIndex >= orbits.size())
        m_selectedOrbitIndex.reset();

    if (m_selectedPoint.has_value()) {
        const auto found = orbitContaining(*m_selectedPoint);
        if (found.has_value())
            m_selectedOrbitIndex = found;
        else
            m_selectedOrbitIndex.reset();
    }

    m_cycleEdit->setEnabled(true);
    m_addGeneratorButton->setEnabled(true);
    m_tabs->setEnabled(true);

    refreshOverview();
    refreshGeneratorsTab();
    refreshOrbitsTab();
    refreshStabilizerTab();
    refreshBsgsTab();
    emit highlightChanged();
}

void AlgebraPanel::refreshHeader()
{
    if (m_session == nullptr)
        return;
    const auto& active = m_session->activeGraph();
    if (active.hasGraph()) {
        const auto* graph = active.graph;
        m_activeGraphLabel->setText(tr("Active graph: %1 [%2] — |V| = %3, |E| = %4")
                                        .arg(qs(active.name), qs(active.id))
                                        .arg(graph->numVertices())
                                        .arg(graph->numEdges()));
        m_activeGraphLabel->setToolTip(tr("Edges and vertex colors of the active graph are checked exactly when generators are inserted."));
        const bool graphIdentityChanged = !m_hasGraphIdentity ||
                                          m_lastGraphId != active.id ||
                                          m_lastGraphVertexCount != graph->numVertices();
        if (graphIdentityChanged) {
            m_hasGraphIdentity = true;
            m_lastGraphId = active.id;
            m_lastGraphVertexCount = graph->numVertices();
            QSignalBlocker blocker(m_degreeSpin);
            m_degreeSpin->setValue(static_cast<int>(std::min<std::size_t>(graph->numVertices(), 4096)));
        }
    } else {
        m_hasGraphIdentity = false;
        m_activeGraphLabel->setText(tr("Active graph: none — abstract groups are allowed but marked unverified."));
        m_activeGraphLabel->setToolTip(tr("With no active graph, generator insertion is not checked against any graph and the group is marked abstract/unverified."));
    }
}

void AlgebraPanel::refreshOverview()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto& group = m_session->group();
    const auto& records = group.originalGenerators();
    std::size_t redundant = 0;
    for (const auto& record : records) {
        if (record.redundant)
            ++redundant;
    }

    m_overviewName->setText(qs(m_session->groupName()));
    m_overviewDegree->setText(QString::number(group.degree()));
    m_overviewGenerators->setText(qs(std::format("{} original ({} redundant) / {} strong",
                                                  records.size(), redundant,
                                                  group.strongGenerators().size())));
    m_overviewOrder->setText(qs(group.orderString()));
    m_overviewOrbits->setText(QString::number(group.orbits().size()));
    m_overviewTrivial->setText(group.isTrivial() ? tr("yes") : tr("no"));
    m_overviewManualBase->setText(tr("[%1] — %2")
                                      .arg(formatPointList(m_session->manualBase()))
                                      .arg(m_session->manualChainIsBase() ? tr("is a base") : tr("not yet a base")));

    m_verificationLabel->setText(qs(m_session->graphVerificationDescription()));
    m_verificationLabel->setToolTip(tr("State: %1\n%2")
                                        .arg(QString::fromLatin1(Groups::graphVerificationStateName(
                                                 m_session->graphVerificationState())),
                                             qs(m_session->graphVerificationDescription())));
    switch (m_session->graphVerificationState()) {
    case Groups::GraphVerificationState::VerifiedSubgroupOfActiveGraph:
        m_verificationLabel->setStyleSheet(QStringLiteral("color: #1b6e35; font-weight: bold;"));
        break;
    case Groups::GraphVerificationState::InvalidatedByGraphChange:
        m_verificationLabel->setStyleSheet(QStringLiteral("color: #b04100; font-weight: bold;"));
        break;
    case Groups::GraphVerificationState::UnverifiedForActiveGraph:
        m_verificationLabel->setStyleSheet(QStringLiteral("color: #8a5a00; font-weight: bold;"));
        break;
    case Groups::GraphVerificationState::NoActiveGraph:
        m_verificationLabel->setStyleSheet(QStringLiteral("color: #4a5560; font-weight: bold;"));
        break;
    case Groups::GraphVerificationState::NoActiveGroup:
        m_verificationLabel->setStyleSheet(QStringLiteral("color: #4a5560;"));
        break;
    }
}

void AlgebraPanel::refreshGeneratorsTab()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto& records = m_session->group().originalGenerators();
    {
        QSignalBlocker blocker(m_generatorsTable);
        m_generatorsTable->clearContents();
        m_generatorsTable->setRowCount(static_cast<int>(records.size()));
        for (std::size_t i = 0; i < records.size(); ++i) {
            const auto& record = records[i];
            const auto moved = Groups::movedPoints(record.permutation);
            const auto fixed = Groups::fixedPoints(record.permutation);

            auto* indexItem = new QTableWidgetItem(QString::number(i));
            indexItem->setData(Qt::UserRole, static_cast<int>(i));
            auto* cycleItem = new QTableWidgetItem(qs(Groups::formatCycleNotation(record.permutation)));
            auto* movedItem = new QTableWidgetItem(tr("%1 moved / %2 fixed").arg(moved.size()).arg(fixed.size()));
            auto* originItem = new QTableWidgetItem(qs(record.origin.describe() + "\n" + generatorStatusText(*m_session, record).toStdString()));
            if (record.redundant)
                originItem->setText(originItem->text() + tr("\nredundant: did not enlarge subgroup"));

            indexItem->setToolTip(tr("Generator index in insertion order."));
            cycleItem->setToolTip(tr("Disjoint cycle notation; omitted points are fixed."));
            movedItem->setToolTip(tr("Moved points: {%1}\nFixed points: {%2}")
                                      .arg(formatPointList(moved), formatPointList(fixed)));
            originItem->setToolTip(tr("Provenance: %1\nCurrent verification: %2")
                                       .arg(qs(record.origin.describe()),
                                            generatorStatusText(*m_session, record)));

            m_generatorsTable->setItem(static_cast<int>(i), 0, indexItem);
            m_generatorsTable->setItem(static_cast<int>(i), 1, cycleItem);
            m_generatorsTable->setItem(static_cast<int>(i), 2, movedItem);
            m_generatorsTable->setItem(static_cast<int>(i), 3, originItem);
        }

        if (m_selectedGeneratorIndex.has_value() &&
            *m_selectedGeneratorIndex < records.size()) {
            m_generatorsTable->selectRow(static_cast<int>(*m_selectedGeneratorIndex));
        } else {
            m_generatorsTable->clearSelection();
        }
    }
    updateMappingDisplay();
}

void AlgebraPanel::updateMappingDisplay()
{
    if (m_session == nullptr || !m_session->hasGroup()) {
        m_mappingDisplay->setPlainText(tr("No group active."));
        return;
    }
    const auto& records = m_session->group().originalGenerators();
    if (!m_selectedGeneratorIndex.has_value() ||
        *m_selectedGeneratorIndex >= records.size()) {
        m_mappingDisplay->setPlainText(tr(
            "Select a generator row to inspect its cycle notation, provenance, status and v -> g(v) mapping.\n"
            "Composition convention: (p*q)(x) = q(p(x)) (right action, as in Permutalib/GAP)."));
        return;
    }

    const std::size_t index = *m_selectedGeneratorIndex;
    const auto& record = records[index];
    const auto moved = Groups::movedPoints(record.permutation);
    const auto fixed = Groups::fixedPoints(record.permutation);

    QString text;
    text += tr("Generator #%1: %2%3\n")
                .arg(index)
                .arg(qs(Groups::formatCycleNotation(record.permutation)))
                .arg(record.redundant ? tr("  [redundant]") : QString{});
    text += tr("Origin: %1\n").arg(qs(record.origin.describe()));
    text += tr("Status: %1\n").arg(generatorStatusText(*m_session, record));
    text += tr("Moved points: {%1}  Fixed points: {%2}\n")
                .arg(formatPointList(moved), formatPointList(fixed));

    if (moved.empty()) {
        text += tr("Action: identity permutation (all points fixed).");
    } else {
        text += tr("Action mapping (v -> g(v)):\n");
        constexpr std::size_t maxListed = 128;
        for (std::size_t i = 0; i < moved.size() && i < maxListed; ++i) {
            const Point point = moved[i];
            text += tr("  %1 -> %2\n").arg(point).arg(record.permutation[point]);
        }
        if (moved.size() > maxListed)
            text += tr("  ... (%1 moved points total)\n").arg(moved.size());
    }

    if (m_selectedPoint.has_value() &&
        static_cast<std::size_t>(*m_selectedPoint) < record.permutation.size()) {
        const Point point = *m_selectedPoint;
        const Point image = record.permutation[point];
        text += tr("Selected point action: %1 -> %2%3")
                    .arg(point)
                    .arg(image)
                    .arg(image == point ? tr(" (fixed)") : QString{});
    } else {
        text += tr("Select a point (graph vertex or Orbits tab) to focus the mapping display on it.");
    }

    m_mappingDisplay->setPlainText(text);
}

void AlgebraPanel::refreshOrbitsTab()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto orbits = m_session->group().orbits();
    {
        QSignalBlocker blocker(m_orbitsList);
        m_orbitsList->clear();
        for (std::size_t i = 0; i < orbits.size(); ++i) {
            const auto label = qs(std::format("O{} = {{{}}} (size {})",
                                              i, [&]() {
                                                  std::string s;
                                                  for (std::size_t j = 0; j < orbits[i].size(); ++j) {
                                                      if (j > 0)
                                                          s += ", ";
                                                      s += std::to_string(orbits[i][j]);
                                                  }
                                                  return s;
                                              }(),
                                              orbits[i].size()));
            auto* item = new QListWidgetItem(orbitSwatch(static_cast<Graph::ColorId>(i)), label);
            item->setData(Qt::UserRole, static_cast<int>(i));
            item->setToolTip(tr("Orbit O%1 (size %2). Click to highlight these vertices on the graph using the same orbit colour.").arg(i).arg(orbits[i].size()));
            m_orbitsList->addItem(item);
        }
        if (m_selectedOrbitIndex.has_value() &&
            *m_selectedOrbitIndex < orbits.size()) {
            m_orbitsList->setCurrentRow(static_cast<int>(*m_selectedOrbitIndex));
        } else {
            m_orbitsList->clearSelection();
        }
    }
    updateOrbitPointsList();
}

void AlgebraPanel::updateOrbitPointsList()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto orbits = m_session->group().orbits();
    {
        QSignalBlocker blocker(m_orbitPointsList);
        m_orbitPointsList->clear();
        if (!m_selectedOrbitIndex.has_value() ||
            *m_selectedOrbitIndex >= orbits.size()) {
            m_orbitInfoLabel->setText(tr("Select an orbit to see its points and highlight them on the graph."));
            return;
        }
        const std::size_t index = *m_selectedOrbitIndex;
        const auto& orbit = orbits[index];
        for (const Point point : orbit) {
            auto* item = new QListWidgetItem(QString::number(point));
            item->setData(Qt::UserRole, static_cast<unsigned int>(point));
            item->setToolTip(tr("Point %1 — click to select it (syncs graph selection, orbit points and stabilizer preview).").arg(point));
            m_orbitPointsList->addItem(item);
        }
        if (m_selectedPoint.has_value()) {
            for (int row = 0; row < m_orbitPointsList->count(); ++row) {
                const auto* item = m_orbitPointsList->item(row);
                if (item != nullptr &&
                    item->data(Qt::UserRole).toUInt() == static_cast<unsigned int>(*m_selectedPoint)) {
                    m_orbitPointsList->setCurrentRow(row);
                    break;
                }
            }
        }
        m_orbitInfoLabel->setText(tr("Orbit O%1 — size %2, points {%3}. Its colour is shared with the graph highlight.")
                                      .arg(index)
                                      .arg(orbit.size())
                                      .arg(formatPointList(orbit)));
    }
}

void AlgebraPanel::refreshStabilizerTab()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto& group = m_session->group();
    const std::size_t degree = group.degree();
    {
        QSignalBlocker blocker(m_pointSpin);
        if (degree > 0) {
            m_pointSpin->setRange(0, static_cast<int>(degree - 1));
            m_pointSpin->setEnabled(true);
            if (m_selectedPoint.has_value())
                m_pointSpin->setValue(static_cast<int>(*m_selectedPoint));
        } else {
            m_pointSpin->setRange(0, 0);
            m_pointSpin->setValue(0);
            m_pointSpin->setEnabled(false);
        }
    }
    m_addBaseButton->setEnabled(degree > 0);
    updateStabilizerPreview();

    m_manualBaseLabel->setText(tr("Manual base sequence: [%1]  (length %2)")
                                   .arg(formatPointList(m_session->manualBase()))
                                   .arg(m_session->manualBase().size()));

    const bool isBase = m_session->manualChainIsBase();
    const auto chain = m_session->manualChain();
    if (isBase) {
        m_manualBaseStatusLabel->setText(tr("Manual sequence is a base: final stabilizer is trivial (order 1)."));
        m_manualBaseStatusLabel->setStyleSheet(QStringLiteral("color: #1b6e35; font-weight: bold;"));
    } else {
        const std::string finalOrder = chain.empty() ? std::string("?") : chain.back().order;
        m_manualBaseStatusLabel->setText(tr("Not yet a base: final stabilizer is still non-trivial (order %1).")
                                             .arg(qs(finalOrder)));
        m_manualBaseStatusLabel->setStyleSheet(QStringLiteral("color: #8a5a00;"));
    }

    updateManualChainTable();
    m_undoBaseButton->setEnabled(!m_session->manualBase().empty());
    m_clearBaseButton->setEnabled(!m_session->manualBase().empty());
}

void AlgebraPanel::updateStabilizerPreview()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto& group = m_session->group();
    if (group.degree() == 0) {
        m_stabilizerOrderLabel->setText(qs(group.orderString()));
        m_stabilizerOrbitLabel->setText(tr("No points (degree 0)."));
        m_stabilizerSizeLabel->setText(qs(group.orderString()));
        m_stabilizerIdentityLabel->setText(tr("Trivial degree-0 case."));
        m_stabilizerTrivialLabel->setText(group.isTrivial() ? tr("yes") : tr("no"));
        m_stabilizerOrbitsLabel->setText(QStringLiteral("—"));
        return;
    }

    const Point point = static_cast<Point>(m_pointSpin->value());
    std::string error;
    const auto info = m_session->pointStabilizer(point, &error);
    if (!info.has_value()) {
        m_stabilizerOrderLabel->setText(tr("Error"));
        m_stabilizerOrbitLabel->setText(qs(error));
        m_stabilizerSizeLabel->setText(QStringLiteral("—"));
        m_stabilizerIdentityLabel->setText(QStringLiteral("—"));
        m_stabilizerTrivialLabel->setText(QStringLiteral("—"));
        m_stabilizerOrbitsLabel->setText(QStringLiteral("—"));
        return;
    }

    std::string orbitText;
    const auto orbits = group.orbits();
    const auto orbit = flip(orbits, point);
    for (std::size_t i = 0; i < orbit.size(); ++i) {
        if (i > 0)
            orbitText += ", ";
        orbitText += std::to_string(orbit[i]);
    }

    m_stabilizerOrderLabel->setText(qs(info->order));
    m_stabilizerOrbitLabel->setText(tr("size %1: {%2}").arg(info->orbitSize).arg(qs(orbitText)));
    m_stabilizerSizeLabel->setText(qs(info->stabilizerOrder));
    m_stabilizerIdentityLabel->setText(tr("%1 [%2]")
                                           .arg(qs(info->orbitStabilizerIdentity))
                                           .arg(info->orbitStabilizerHolds ? tr("verified") : tr("FAILED")));
    m_stabilizerIdentityLabel->setStyleSheet(info->orbitStabilizerHolds
                                                 ? QStringLiteral("color: #1b6e35;")
                                                 : QStringLiteral("color: #b00020; font-weight: bold;"));
    m_stabilizerIdentityLabel->setToolTip(tr("Exact arbitrary-precision identity |G| = |Orb_G(point)| * |Stab_G(point)|."));
    m_stabilizerTrivialLabel->setText(info->trivial ? tr("yes") : tr("no"));
    m_stabilizerOrbitsLabel->setText(formatOrbitsQ(info->stabilizerOrbits));
    m_stabilizerOrbitsLabel->setToolTip(tr("Orbits of Stab_G(point) on all %1 points. Point %2 is fixed at the start of each orbit.")
                                            .arg(group.degree())
                                            .arg(point));
}

void AlgebraPanel::updateManualChainTable()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto chain = m_session->manualChain();
    QSignalBlocker blocker(m_manualChainTable);
    m_manualChainTable->clearContents();
    m_manualChainTable->setRowCount(static_cast<int>(chain.size()));
    for (std::size_t i = 0; i < chain.size(); ++i) {
        const auto& level = chain[i];
        QString levelText;
        if (level.index == 0) {
            levelText = tr("0: G");
        } else {
            levelText = tr("%1: Stab(%2)").arg(level.index).arg(level.basePoint.value_or(0));
        }
        const QString baseText = level.basePoint.has_value()
            ? QString::number(*level.basePoint)
            : QStringLiteral("—");
        const QString orbitStabText = level.index == 0
            ? QStringLiteral("—")
            : tr("%1 [%2]").arg(qs(level.orbitStabilizerIdentity),
                                level.orbitStabilizerHolds ? tr("verified") : tr("FAILED"));

        auto* levelItem = new QTableWidgetItem(levelText);
        auto* baseItem = new QTableWidgetItem(baseText);
        auto* orderItem = new QTableWidgetItem(qs(level.order));
        auto* orbitsItem = new QTableWidgetItem(formatOrbitsQ(level.orbits));
        auto* identityItem = new QTableWidgetItem(orbitStabText);

        levelItem->setToolTip(tr("Level %1; trivial: %2").arg(level.index).arg(level.trivial ? tr("yes") : tr("no")));
        orbitsItem->setToolTip(tr("Orbits at this level: %1").arg(formatOrbitsQ(level.orbits)));
        if (level.index > 0) {
            baseItem->setToolTip(tr("Orbit of base point %1 in previous level: {%2} (size %3)")
                                     .arg(*level.basePoint)
                                     .arg(formatPointList(level.previousOrbit))
                                     .arg(level.orbitSize));
        }

        m_manualChainTable->setItem(static_cast<int>(i), 0, levelItem);
        m_manualChainTable->setItem(static_cast<int>(i), 1, baseItem);
        m_manualChainTable->setItem(static_cast<int>(i), 2, orderItem);
        m_manualChainTable->setItem(static_cast<int>(i), 3, orbitsItem);
        m_manualChainTable->setItem(static_cast<int>(i), 4, identityItem);
    }
    m_manualChainTable->resizeRowsToContents();
}

void AlgebraPanel::refreshBsgsTab()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    const auto info = m_session->bsgsInfo();

    m_bsgsSummaryLabel->setText(tr("Order: %1 | Trivial chain: %2 | Levels: %3")
                                    .arg(qs(info.order))
                                    .arg(info.levels.empty() ? tr("yes") : tr("no"))
                                    .arg(info.levels.size()));
    m_bsgsBaseLabel->setText(tr("Automatically chosen base: [%1]")
                                 .arg(formatPointList(info.base)));
    QStringList strong;
    for (const auto& generator : info.strongGenerators)
        strong << qs(Groups::formatCycleNotation(generator));
    m_bsgsStrongLabel->setText(tr("Strong generators: %1")
                                   .arg(strong.isEmpty() ? QStringLiteral("()") : strong.join(QStringLiteral(", "))));

    QSignalBlocker blocker(m_bsgsTable);
    m_bsgsTable->clearContents();
    m_bsgsTable->setRowCount(static_cast<int>(info.levels.size()));
    for (std::size_t i = 0; i < info.levels.size(); ++i) {
        const auto& level = info.levels[i];
        QStringList levelGens;
        for (const auto& generator : level.generators)
            levelGens << qs(Groups::formatCycleNotation(generator));
        auto* indexItem = new QTableWidgetItem(QString::number(level.index));
        auto* baseItem = new QTableWidgetItem(QString::number(level.basePoint));
        auto* orbitItem = new QTableWidgetItem(formatPointList(level.orbit));
        auto* sizeItem = new QTableWidgetItem(QString::number(level.orbit.size()));
        auto* orderItem = new QTableWidgetItem(qs(level.levelOrder));
        auto* gensItem = new QTableWidgetItem(levelGens.isEmpty() ? QStringLiteral("—") : levelGens.join(QStringLiteral(", ")));
        baseItem->setToolTip(tr("First point in this level's Permutalib orbit (the chain base point)."));
        orbitItem->setToolTip(tr("Orbit stored in this Permutalib stabilizer-chain level: {%1}").arg(formatPointList(level.orbit)));
        orderItem->setToolTip(tr("Product of orbit sizes from this level downward in Permutalib's chain."));
        m_bsgsTable->setItem(static_cast<int>(i), 0, indexItem);
        m_bsgsTable->setItem(static_cast<int>(i), 1, baseItem);
        m_bsgsTable->setItem(static_cast<int>(i), 2, orbitItem);
        m_bsgsTable->setItem(static_cast<int>(i), 3, sizeItem);
        m_bsgsTable->setItem(static_cast<int>(i), 4, orderItem);
        m_bsgsTable->setItem(static_cast<int>(i), 5, gensItem);
    }

    if (info.levels.empty()) {
        m_bsgsCheckLabel->setText(tr("Trivial group: Permutalib reports no non-trivial orbit levels; product of orbit sizes = 1 = |G|."));
        m_bsgsCheckLabel->setStyleSheet(QStringLiteral("color: #1b6e35;"));
    } else {
        const auto& top = info.levels.front();
        const bool matches = top.levelOrder == info.order;
        m_bsgsCheckLabel->setText(tr("Product of orbit sizes along chain (level 0): %1 | matches |G| = %2: %3")
                                      .arg(qs(top.levelOrder), qs(info.order),
                                           matches ? tr("yes") : tr("NO")));
        m_bsgsCheckLabel->setStyleSheet(matches
                                            ? QStringLiteral("color: #1b6e35;")
                                            : QStringLiteral("color: #b00020; font-weight: bold;"));
    }
}

std::optional<std::size_t> AlgebraPanel::orbitContaining(Point point) const
{
    if (m_session == nullptr || !m_session->hasGroup())
        return std::nullopt;
    const auto orbits = m_session->group().orbits();
    for (std::size_t i = 0; i < orbits.size(); ++i) {
        if (std::find(orbits[i].begin(), orbits[i].end(), point) != orbits[i].end())
            return i;
    }
    return std::nullopt;
}

void AlgebraPanel::selectPointFromGraph(Point point)
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    if (static_cast<std::size_t>(point) >= m_session->group().degree()) {
        setStatusMessage(tr("Graph vertex %1 is outside the active group degree %2.")
                             .arg(point)
                             .arg(m_session->group().degree()),
                         true);
        return;
    }
    selectPoint(point);
}

void AlgebraPanel::clearPointSelection()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    if (!m_selectedPoint.has_value())
        return;
    selectPoint(std::nullopt);
}

void AlgebraPanel::selectPoint(std::optional<Point> point)
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    if (point.has_value() &&
        static_cast<std::size_t>(*point) >= m_session->group().degree()) {
        return;
    }

    m_selectedPoint = point;
    if (m_selectedPoint.has_value()) {
        const auto found = orbitContaining(*m_selectedPoint);
        if (found.has_value())
            m_selectedOrbitIndex = found;
        else
            m_selectedOrbitIndex.reset();
    }

    {
        QSignalBlocker blocker(m_pointSpin);
        if (m_selectedPoint.has_value() && m_pointSpin->isEnabled())
            m_pointSpin->setValue(static_cast<int>(*m_selectedPoint));
    }
    {
        QSignalBlocker blockOrbits(m_orbitsList);
        if (m_selectedOrbitIndex.has_value() &&
            *m_selectedOrbitIndex < static_cast<std::size_t>(m_orbitsList->count())) {
            m_orbitsList->setCurrentRow(static_cast<int>(*m_selectedOrbitIndex));
        } else {
            m_orbitsList->clearSelection();
        }
    }
    updateOrbitPointsList();
    updateStabilizerPreview();
    updateMappingDisplay();
    emit highlightChanged();
}

GraphAlgebraOverlay AlgebraPanel::currentOverlay() const
{
    GraphAlgebraOverlay overlay;
    if (m_session == nullptr || !m_session->hasGroup())
        return overlay;

    const auto& group = m_session->group();
    const std::size_t degree = group.degree();
    QStringList lines;

    if (m_selectedPoint.has_value() &&
        static_cast<std::size_t>(*m_selectedPoint) < degree) {
        overlay.selectedPoint = static_cast<Graph::VertexId>(*m_selectedPoint);
        lines << tr("point %1").arg(*m_selectedPoint);
    }

    const auto orbits = group.orbits();
    if (m_selectedOrbitIndex.has_value() &&
        *m_selectedOrbitIndex < orbits.size()) {
        const std::size_t orbitIndex = *m_selectedOrbitIndex;
        overlay.orbitColorId = static_cast<Graph::ColorId>(orbitIndex);
        overlay.orbitVertices.reserve(orbits[orbitIndex].size());
        for (const Point point : orbits[orbitIndex])
            overlay.orbitVertices.push_back(static_cast<Graph::VertexId>(point));
        lines << tr("Orbit O%1 = {%2} (size %3)")
                     .arg(orbitIndex)
                     .arg(formatPointList(orbits[orbitIndex]))
                     .arg(orbits[orbitIndex].size());
    }

    const auto& records = group.originalGenerators();
    if (m_selectedGeneratorIndex.has_value() &&
        *m_selectedGeneratorIndex < records.size()) {
        const std::size_t generatorIndex = *m_selectedGeneratorIndex;
        const auto& record = records[generatorIndex];
        const auto& permutation = record.permutation;
        for (std::size_t i = 0; i < permutation.size() && i < degree; ++i) {
            if (permutation[i] != static_cast<Point>(i)) {
                overlay.actionMapping.emplace_back(
                    static_cast<Graph::VertexId>(i),
                    static_cast<Graph::VertexId>(permutation[i]));
            }
        }
        if (m_selectedPoint.has_value() &&
            static_cast<std::size_t>(*m_selectedPoint) < permutation.size()) {
            overlay.actionDomain = static_cast<Graph::VertexId>(*m_selectedPoint);
            overlay.actionImage = static_cast<Graph::VertexId>(permutation[*m_selectedPoint]);
        }

        QString genLine = tr("g%1 = %2").arg(generatorIndex)
                              .arg(qs(Groups::formatCycleNotation(permutation)));
        if (overlay.actionDomain.has_value() && overlay.actionImage.has_value()) {
            genLine += tr(" : %1 -> %2").arg(*overlay.actionDomain).arg(*overlay.actionImage);
        } else if (!overlay.actionMapping.empty()) {
            QStringList pairs;
            constexpr std::size_t maxPairs = 6;
            for (std::size_t i = 0; i < overlay.actionMapping.size() && i < maxPairs; ++i) {
                pairs << tr("%1->%2")
                             .arg(overlay.actionMapping[i].first)
                             .arg(overlay.actionMapping[i].second);
            }
            if (overlay.actionMapping.size() > maxPairs)
                pairs << tr("...");
            genLine += tr(" : %1").arg(pairs.join(QStringLiteral(", ")));
        }
        if (record.redundant)
            genLine += tr(" [redundant]");
        lines << genLine;
    }

    overlay.infoText = lines.join(QStringLiteral("  |  "));
    return overlay;
}

void AlgebraPanel::onCreateGroupClicked()
{
    if (m_session == nullptr)
        return;
    const std::size_t degree = static_cast<std::size_t>(m_degreeSpin->value());
    const std::string name = m_nameEdit->text().trimmed().toStdString();
    m_session->createGroup(degree, name);
    m_selectedPoint.reset();
    m_selectedOrbitIndex.reset();
    m_selectedGeneratorIndex.reset();
    refreshFromSession();
    const QString message = tr("Created group '%1' of degree %2. %3")
                                .arg(qs(m_session->groupName()))
                                .arg(m_session->group().degree())
                                .arg(qs(m_session->graphVerificationDescription()));
    setStatusMessage(message, false);
    emit messageEmitted(message);
}

void AlgebraPanel::onAddGeneratorClicked()
{
    if (m_session == nullptr)
        return;
    if (!m_session->hasGroup()) {
        setStatusMessage(tr("Create a group before adding a generator."), true);
        return;
    }
    const QString text = m_cycleEdit->text().trimmed();
    if (text.isEmpty()) {
        setStatusMessage(tr("Enter cycle notation such as (0 1 2), or () for identity."), true);
        return;
    }

    const auto outcome = m_session->addGeneratorText(text.toStdString());
    if (outcome.accepted() && outcome.generatorIndex.has_value())
        m_selectedGeneratorIndex = outcome.generatorIndex;
    refreshFromSession();
    const QString message = tr("[%1] %2")
                                .arg(QString::fromLatin1(Groups::insertionStatusName(outcome.status)),
                                     qs(outcome.message));
    setStatusMessage(message, !outcome.accepted());
    emit messageEmitted(message);
    if (outcome.accepted())
        m_cycleEdit->clear();
}

void AlgebraPanel::onGeneratorSelectionChanged()
{
    if (m_updating || m_session == nullptr || !m_session->hasGroup())
        return;
    const auto selected = m_generatorsTable->selectionModel() != nullptr
        ? m_generatorsTable->selectionModel()->selectedRows()
        : QModelIndexList{};
    if (selected.isEmpty()) {
        m_selectedGeneratorIndex.reset();
    } else {
        const int row = selected.front().row();
        const auto& records = m_session->group().originalGenerators();
        if (row >= 0 && static_cast<std::size_t>(row) < records.size())
            m_selectedGeneratorIndex = static_cast<std::size_t>(row);
        else
            m_selectedGeneratorIndex.reset();
    }
    updateMappingDisplay();
    emit highlightChanged();
}

void AlgebraPanel::onOrbitSelectionChanged()
{
    if (m_updating || m_session == nullptr || !m_session->hasGroup())
        return;
    const auto selected = m_orbitsList->selectedItems();
    if (selected.isEmpty()) {
        m_selectedOrbitIndex.reset();
        updateOrbitPointsList();
        emit highlightChanged();
        return;
    }

    const auto* item = selected.front();
    const int index = item->data(Qt::UserRole).toInt();
    const auto orbits = m_session->group().orbits();
    if (index >= 0 && static_cast<std::size_t>(index) < orbits.size()) {
        m_selectedOrbitIndex = static_cast<std::size_t>(index);
        const auto& orbit = orbits[*m_selectedOrbitIndex];
        // Keep the selected point coherent with the selected orbit: if the
        // prior point is in another orbit, focus the orbit's first point.
        const bool pointInOrbit = m_selectedPoint.has_value() &&
            std::find(orbit.begin(), orbit.end(), *m_selectedPoint) != orbit.end();
        if (!orbit.empty() && !pointInOrbit) {
            m_selectedPoint = orbit.front();
            QSignalBlocker blocker(m_pointSpin);
            if (m_pointSpin->isEnabled())
                m_pointSpin->setValue(static_cast<int>(*m_selectedPoint));
        }
    }
    updateOrbitPointsList();
    updateStabilizerPreview();
    updateMappingDisplay();
    emit highlightChanged();
}

void AlgebraPanel::onOrbitPointSelectionChanged()
{
    if (m_updating || m_session == nullptr || !m_session->hasGroup())
        return;
    const auto selected = m_orbitPointsList->selectedItems();
    if (selected.isEmpty())
        return;
    const Point point = static_cast<Point>(selected.front()->data(Qt::UserRole).toUInt());
    selectPoint(point);
}

void AlgebraPanel::onPointSpinChanged(int value)
{
    if (m_updating || m_session == nullptr || !m_session->hasGroup())
        return;
    selectPoint(static_cast<Point>(value));
}

void AlgebraPanel::onAddBasePointClicked()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    if (m_session->group().degree() == 0) {
        setStatusMessage(tr("Degree 0 has no base points."), true);
        return;
    }
    const Point point = m_selectedPoint.value_or(static_cast<Point>(m_pointSpin->value()));
    std::string error;
    if (!m_session->addBasePoint(point, &error)) {
        setStatusMessage(qs(error), true);
        return;
    }
    refreshFromSession();
    const QString message = tr("Added point %1 to manual base: [%2] | is base: %3")
                                .arg(point)
                                .arg(formatPointList(m_session->manualBase()))
                                .arg(m_session->manualChainIsBase() ? tr("yes") : tr("no"));
    setStatusMessage(message, false);
    emit messageEmitted(message);
}

void AlgebraPanel::onUndoBasePointClicked()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    std::string error;
    if (!m_session->removeLastBasePoint(&error)) {
        setStatusMessage(qs(error), true);
        return;
    }
    refreshFromSession();
    const QString message = tr("Removed last base point; manual base: [%1] | is base: %2")
                                .arg(formatPointList(m_session->manualBase()))
                                .arg(m_session->manualChainIsBase() ? tr("yes") : tr("no"));
    setStatusMessage(message, false);
    emit messageEmitted(message);
}

void AlgebraPanel::onClearBaseClicked()
{
    if (m_session == nullptr || !m_session->hasGroup())
        return;
    m_session->clearManualBase();
    refreshFromSession();
    const QString message = tr("Cleared manual base.");
    setStatusMessage(message, false);
    emit messageEmitted(message);
}

void AlgebraPanel::setStatusMessage(const QString& message, bool error)
{
    if (m_setupStatus == nullptr)
        return;
    m_setupStatus->setText(message);
    m_setupStatus->setToolTip(message);
    m_setupStatus->setStyleSheet(error
                                    ? QStringLiteral("color: #b00020; font-weight: bold;")
                                    : QStringLiteral("color: #1b5e20;"));
}

} // namespace QuasiLab::UI
