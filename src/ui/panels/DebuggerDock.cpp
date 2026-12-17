#include "quasilab/ui/panels/DebuggerDock.h"

#include <QLabel>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace QuasiLab::UI {

DebuggerDock::DebuggerDock(QWidget* parent)
    : QDockWidget(tr("Algorithm Debugger"), parent)
{
    setObjectName("AlgorithmDebuggerDock");
    setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
    setupUi();
}

void DebuggerDock::setupUi()
{
    auto* container = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    auto* headerLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(tr("<b>Algorithm:</b> Ready"), container);
    m_stepLabel   = new QLabel(tr("<b>Step:</b> 0"), container);
    headerLayout->addWidget(m_statusLabel);
    headerLayout->addSpacing(20);
    headerLayout->addWidget(m_stepLabel);
    headerLayout->addStretch(1);

    auto* btnRun   = new QPushButton(tr("Run"), container);
    auto* btnStep  = new QPushButton(tr("Step"), container);
    auto* btnPause = new QPushButton(tr("Pause"), container);
    auto* btnReset = new QPushButton(tr("Reset"), container);

    connect(btnRun,   &QPushButton::clicked, this, &DebuggerDock::runRequested);
    connect(btnStep,  &QPushButton::clicked, this, &DebuggerDock::stepRequested);
    connect(btnPause, &QPushButton::clicked, this, &DebuggerDock::pauseRequested);
    connect(btnReset, &QPushButton::clicked, this, &DebuggerDock::resetRequested);

    headerLayout->addWidget(btnRun);
    headerLayout->addWidget(btnStep);
    headerLayout->addWidget(btnPause);
    headerLayout->addWidget(btnReset);

    m_historyView = new QPlainTextEdit(container);
    m_historyView->setObjectName("DebuggerHistoryView");
    m_historyView->setReadOnly(true);
    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::TypeWriter);
    monoFont.setPointSize(9);
    m_historyView->setFont(monoFont);
    m_historyView->appendPlainText(tr("[Event Log] System initialized with Graph Core."));

    mainLayout->addLayout(headerLayout);
    mainLayout->addWidget(m_historyView, 1);

    setWidget(container);
}

void DebuggerDock::setAlgorithmName(const QString& name)
{
    m_statusLabel->setText(tr("<b>Algorithm:</b> %1").arg(name));
}

void DebuggerDock::setStepNumber(int step)
{
    m_stepLabel->setText(tr("<b>Step:</b> %1").arg(step));
}

void DebuggerDock::logMessage(const QString& msg)
{
    m_historyView->appendPlainText(msg);
}

} // namespace QuasiLab::UI