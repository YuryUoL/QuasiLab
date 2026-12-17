#include "quasilab/ui/panels/ConsoleDock.h"

#include <QPlainTextEdit>
#include <QLineEdit>
#include <QVBoxLayout>

namespace QuasiLab::UI {

ConsoleDock::ConsoleDock(QWidget* parent)
    : QDockWidget(tr("Mathematical Console"), parent)
{
    setObjectName("ConsoleDock");
    setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
    setupUi();
}

void ConsoleDock::setupUi()
{
    auto* container = new QWidget(this);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    m_output = new QPlainTextEdit(container);
    m_output->setObjectName("ConsoleOutputText");
    m_output->setReadOnly(true);
    QFont monoFont("Monospace");
    monoFont.setStyleHint(QFont::TypeWriter);
    monoFont.setPointSize(10);
    m_output->setFont(monoFont);

    m_output->appendPlainText(tr("=== QuasiLab Mathematical Console ==="));
    m_output->appendPlainText(tr("Active graph core initialized."));
    m_output->appendPlainText(tr("Type 'help' for available commands.\n"));

    m_input = new QLineEdit(container);
    m_input->setObjectName("ConsoleInputLine");
    m_input->setFont(monoFont);
    m_input->setPlaceholderText(tr("Enter command (e.g., info, cycle <n>, clear)..."));

    connect(m_input, &QLineEdit::returnPressed, this, &ConsoleDock::onReturnPressed);

    layout->addWidget(m_output, 1);
    layout->addWidget(m_input, 0);

    setWidget(container);
}

void ConsoleDock::appendOutput(const QString& text)
{
    m_output->appendPlainText(text);
}

void ConsoleDock::clearOutput()
{
    m_output->clear();
}

void ConsoleDock::onReturnPressed()
{
    QString cmd = m_input->text().trimmed();
    if (cmd.isEmpty()) return;

    m_output->appendPlainText(QString("> %1").arg(cmd));
    m_input->clear();
    emit commandEntered(cmd);
}

} // namespace QuasiLab::UI