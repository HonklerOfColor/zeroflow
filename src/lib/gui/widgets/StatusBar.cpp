/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "StatusBar.h"
#include "common/Constants.h"
#include "common/Settings.h"
#include "gui/StyleUtils.h"

#include <QColor>
#include <algorithm>
#include <QEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QTimer>

namespace {
const QColor kIdle(142, 142, 147);   // grey: not running
const QColor kBusy(255, 159, 10);    // amber: starting, connecting, waiting
const QColor kOk(52, 199, 89);       // green: connected
const QColor kError(255, 69, 58);    // red: disconnected
} // namespace

StatusBar::StatusBar(QWidget *parent)
    : QStatusBar{parent},
      m_btnFingerprint{new QPushButton(this)},
      m_lblSecurityIcon{new QLabel(this)},
      m_lblStatus{new QLabel(this)},
      m_statusPill{new QFrame(this)},
      m_lblDot{new QLabel(this)},
      m_lblLatency{new QLabel(this)},
      m_btnUpdate{new QPushButton(this)},
      m_retryTimer{new QTimer(this)}
{
  static const auto btnHeight = height() - 2;
  static const auto btnSize = QSize(btnHeight, btnHeight);
  static const auto iconSize = QSize(fontMetrics().height() + 2, fontMetrics().height() + 2);

  // sits in the main window's content, not at the window edge
  setSizeGripEnabled(false);
  setStyleSheet(
      QStringLiteral("QStatusBar { background: transparent; border: none; } QStatusBar::item { border: none; }")
  );

  m_btnFingerprint->setFlat(true);
  m_btnFingerprint->setIcon(deskflow::gui::symbolIcon(QStringLiteral("fingerprint"), QStringLiteral("touchid")));
  m_btnFingerprint->setFixedSize(btnSize);
  m_btnFingerprint->setIconSize(iconSize);
  connect(m_btnFingerprint, &QPushButton::clicked, this, &StatusBar::requestShowMyFingerprints);

  m_lblSecurityIcon->setVisible(false);
  m_lblSecurityIcon->setFixedSize(iconSize);
  m_lblSecurityIcon->setScaledContents(true);

  m_lblStatus->setText(tr("%1 is not running").arg(kAppName));
  // status pill: coloured dot and text on a tinted rounded background, left aligned
  m_statusPill->setObjectName(QStringLiteral("statusPill"));
  auto *pillLayout = new QHBoxLayout(m_statusPill);
  pillLayout->setContentsMargins(8, 2, 10, 2);
  pillLayout->setSpacing(6);
  m_lblDot->setFixedSize(10, 10);
  pillLayout->addWidget(m_lblDot);
  pillLayout->addWidget(m_lblStatus);
  m_lblLatency->setVisible(false);
  pillLayout->addWidget(m_lblLatency);

  auto *dotOpacity = new QGraphicsOpacityEffect(m_lblDot);
  m_lblDot->setGraphicsEffect(dotOpacity);
  m_pulse = new QPropertyAnimation(dotOpacity, "opacity", this);
  m_pulse->setDuration(1400);
  m_pulse->setKeyValueAt(0.0, 1.0);
  m_pulse->setKeyValueAt(0.5, 0.25);
  m_pulse->setKeyValueAt(1.0, 1.0);
  m_pulse->setEasingCurve(QEasingCurve::InOutSine);
  m_pulse->setLoopCount(-1);

  auto *statusRow = new QWidget(this);
  auto *rowLayout = new QHBoxLayout(statusRow);
  rowLayout->setContentsMargins(0, 0, 0, 0);
  rowLayout->addWidget(m_statusPill);
  rowLayout->addStretch();
  insertPermanentWidget(0, statusRow, 1);

  m_btnUpdate->setVisible(false);
  m_btnUpdate->setFlat(true);
  m_btnUpdate->setLayoutDirection(Qt::RightToLeft);
  m_btnUpdate->setIcon(QIcon::fromTheme(QStringLiteral("software-updates-release")));
  m_btnUpdate->setFixedHeight(btnHeight);
  m_btnUpdate->setIconSize(iconSize);
  insertPermanentWidget(1, m_btnUpdate);
  insertPermanentWidget(2, m_lblSecurityIcon);
  insertPermanentWidget(3, m_btnFingerprint);
  connect(m_btnUpdate, &QPushButton::clicked, this, &StatusBar::requestUpdateVersion);

  m_retryTimer->setInterval(1000);
  m_retryTimer->setSingleShot(false);
  connect(m_retryTimer, &QTimer::timeout, this, &StatusBar::updateTimerLabel);

  updateText();
  setIndicator(kIdle, false);
  adjustSize();
}

// clang-format off
void StatusBar::setStatus(ConnectionState connectionState, ProcessState processState, bool isServer)
{
  if (m_retryTimer->isActive())
    m_retryTimer->stop();

  if (processState != ProcessState::Started || connectionState != ConnectionState::Connected) {
    m_latencies.clear();
    updateLatencyLabel();
  }
  setSecurityIconVisible(false);
  switch (processState) {
    using enum ProcessState;
    case Starting:
      m_connectionInterval = -1;
      m_lblStatus->setText(tr("%1 is starting...").arg(kAppName));
      setIndicator(kBusy, true);
      break;

    case RetryPending:
      m_connectionInterval = -1;
      m_lblStatus->setText(tr("%1 will retry in a moment...").arg(kAppName));
      setIndicator(kBusy, true);
      break;

    case Stopping:
        m_connectionInterval = -1;
      m_lblStatus->setText(tr("%1 is stopping...").arg(kAppName));
      setIndicator(kIdle, true);
      break;

    case Stopped:
      m_connectionInterval = -1;
      m_lblStatus->setText(tr("%1 is not running").arg(kAppName));
      setIndicator(kIdle, false);
      break;

    case Started: {
      switch (connectionState) {
        using enum ConnectionState;

        case Listening: {
          if (isServer) {
            setSecurityIconVisible(true);
            m_lblStatus->setText(tr("%1 is waiting for clients").arg(kAppName));
          }
          setIndicator(kBusy, true);
          break;
        }

        case Connecting:
          setIndicator(kBusy, true);
          updateTimerLabel();
          if (Settings::value(Settings::Client::DynamicConnectionRetry).toBool())
            m_retryTimer->start();
          break;

        case Connected: {
          setSecurityIconVisible(true);
          setIndicator(kOk, false);
          m_connectionInterval = -1;
          if (!isServer) {
            m_lblStatus->setText(tr("%1 is connected as client of %2")
                                     .arg(kAppName, Settings::value(Settings::Client::RemoteHost).toString()));
          }
          break;
        }

        case Disconnected:
          m_lblStatus->setText(tr("%1 is disconnected").arg(kAppName));
          setIndicator(kError, false);
          m_connectionInterval = -1;
          break;
      }
    }
  }
}
// clang-format on
void StatusBar::setServerClients(const QStringList &clients)
{
  for (const auto &name : m_latencies.keys()) {
    if (!clients.contains(name))
      m_latencies.remove(name);
  }
  updateLatencyLabel();

  if (clients.isEmpty()) {
    m_lblStatus->setText(tr("%1 is waiting for clients").arg(kAppName));
    m_lblStatus->setToolTip("");
    setIndicator(kBusy, true);
    return;
  }
  setIndicator(kOk, false);
  const auto clientCount = static_cast<int>(clients.size());
  static const auto comma = QStringLiteral(", ");
  static const auto newLine = QStringLiteral("\n");
  //: Shown when in server mode and at least 1 client is connected
  //: %1 is replaced by the app name
  //: %2 will be a list of at least one client
  //: %n will be replaced by the number of clients (n is >=1), it is not requried to be in the translation
  const auto text = tr("%1 is connected, with %n client(s): %2", "", clientCount).arg(kAppName, clients.join(comma));
  m_lblStatus->setText(text);

  const auto toolTipString = clientCount == 1 ? "" : tr("Clients:\n %1").arg(clients.join(newLine));
  m_lblStatus->setToolTip(toolTipString);
}

void StatusBar::setSecurityIconVisible(bool visible)
{
  m_lblSecurityIcon->setVisible(visible);
}

void StatusBar::setConnectionInterval(int newInterval)
{
  m_connectionInterval = newInterval;
}

bool StatusBar::securityIconVisible() const
{
  return m_lblSecurityIcon->isVisible();
}

void StatusBar::setBtnFingerprintVisible(bool visible)
{
  m_btnFingerprint->setVisible(visible);
}

void StatusBar::updateFound(const QString &version)
{
  m_btnUpdate->setVisible(true);
  m_btnUpdate->setToolTip(tr("A new version v%1 is available").arg(version));
}

void StatusBar::changeEvent(QEvent *e)
{
  QStatusBar::changeEvent(e);
  if (e->type() == QEvent::LanguageChange)
    updateText();
  else if (e->type() == QEvent::PaletteChange)
    setSecurityIcon(m_encrypted); // the pixmap was drawn for the old palette
}

void StatusBar::updateText()
{
  m_btnFingerprint->setToolTip(tr("View local fingerprint"));
  m_btnUpdate->setText(tr("Update available"));
  setSecurityLevel(m_securityLevel);
}

void StatusBar::updateTimerLabel()
{
  QString text;
  if (m_connectionInterval < 2 || !Settings::value(Settings::Client::DynamicConnectionRetry).toBool()) {
    text = tr("%1 is connecting...").arg(kAppName);
  } else {
    text = tr("%1 is waiting %2 seconds before the next retry").arg(kAppName, QString::number(m_connectionInterval));
    m_connectionInterval--;
  }
  m_lblStatus->setText(text);
}

void StatusBar::setSecurityIcon(bool encrypted)
{
  const auto icon = QIcon::fromTheme(encrypted ? QIcon::ThemeIcon::SecurityHigh : QIcon::ThemeIcon::SecurityLow);
  m_lblSecurityIcon->setPixmap(icon.pixmap(QSize(32, 32)));
  m_encrypted = encrypted;
  setSecurityLevel(m_securityLevel);
}

void StatusBar::setSecurityLevel(const QString &securityLevel)
{
  m_securityLevel = securityLevel;
  const auto txt = m_encrypted ? tr("%1 Encryption Enabled").arg(m_securityLevel) : tr("Encryption Disabled");
  m_lblSecurityIcon->setToolTip(txt);
}

void StatusBar::setIndicator(const QColor &color, bool pulsing)
{
  m_lblDot->setStyleSheet(QStringLiteral("background-color: %1; border-radius: 5px;").arg(color.name()));
  m_statusPill->setStyleSheet(QStringLiteral("#statusPill { background-color: rgba(%1, %2, %3, 40); border-radius: 10px; }")
                                  .arg(color.red())
                                  .arg(color.green())
                                  .arg(color.blue()));
  if (pulsing) {
    if (m_pulse->state() == QAbstractAnimation::Stopped) {
      m_pulse->start();
      if (!isVisible())
        m_pulse->pause();
    }
  } else {
    m_pulse->stop();
    static_cast<QGraphicsOpacityEffect *>(m_lblDot->graphicsEffect())->setOpacity(1.0);
  }
}

// the pulse repaints about 60 times a second, so it only runs while the window is shown (not in the tray)
void StatusBar::showEvent(QShowEvent *e)
{
  QStatusBar::showEvent(e);
  if (m_pulse->state() == QAbstractAnimation::Paused)
    m_pulse->resume();
}

void StatusBar::hideEvent(QHideEvent *e)
{
  QStatusBar::hideEvent(e);
  if (m_pulse->state() == QAbstractAnimation::Running)
    m_pulse->pause();
}

void StatusBar::setClientLatency(const QString &client, double milliseconds)
{
  m_latencies.insert(client, milliseconds);
  updateLatencyLabel();
}

void StatusBar::updateLatencyLabel()
{
  if (m_latencies.isEmpty()) {
    m_lblLatency->setVisible(false);
    m_lblLatency->setToolTip({});
    Q_EMIT latencyChanged({}, -1.0);
    return;
  }

  const auto format = [](double ms) {
    return QStringLiteral("%1 ms").arg(ms, 0, 'f', ms < 10.0 ? 1 : 0);
  };

  QStringList lines;
  double worst = 0.0;
  for (auto it = m_latencies.cbegin(); it != m_latencies.cend(); ++it) {
    worst = std::max(worst, it.value());
    lines.append(QStringLiteral("%1: %2").arg(it.key(), format(it.value())));
  }

  //: Round trip time to the connected client(s), %1 is e.g. "0.8 ms"
  m_lblLatency->setText(
      m_latencies.size() == 1 ? QStringLiteral("· %1").arg(format(worst)) : tr("· max %1").arg(format(worst))
  );
  m_lblLatency->setToolTip(tr("Round trip time, measured every few seconds:\n%1").arg(lines.join('\n')));
  m_lblLatency->setVisible(true);
  Q_EMIT latencyChanged(format(worst), worst);
}
