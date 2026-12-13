/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QMap>
#include <QStatusBar>

#include "common/Enums.h"

class QPushButton;
class QLabel;
class QFrame;
class QPropertyAnimation;

using ProcessState = deskflow::core::ProcessState;
using ConnectionState = deskflow::core::ConnectionState;

class StatusBar : public QStatusBar
{
  Q_OBJECT
public:
  explicit StatusBar(QWidget *parent = nullptr);
  void setStatus(ConnectionState connectionState, ProcessState processState, bool isServer);
  void setServerClients(const QStringList &clients);
  void setClientLatency(const QString &client, double milliseconds);
  void setSecurityIconVisible(bool visible);
  void setConnectionInterval(int newInterval);
  bool securityIconVisible() const;
  void updateSecurityInfo(bool encrypted);
  void setSecurityIcon(bool encrypted);
  void setSecurityLevel(const QString &securityLevel);
  void setBtnFingerprintVisible(bool visible);
  void updateFound(const QString &version);

Q_SIGNALS:
  void requestShowMyFingerprints();
  void requestUpdateVersion();
  void latencyChanged(const QString &text, double worstMs); // e.g. "0.7 ms" and 0.7; empty and -1 when unknown

protected:
  void changeEvent(QEvent *e) override;
  void showEvent(QShowEvent *e) override;
  void hideEvent(QHideEvent *e) override;

private:
  void updateText();
  void updateTimerLabel();
  void setIndicator(const QColor &color, bool pulsing);
  void updateLatencyLabel();
  QPushButton *m_btnFingerprint = nullptr;
  QLabel *m_lblSecurityIcon = nullptr;
  QLabel *m_lblStatus = nullptr;
  QFrame *m_statusPill = nullptr;
  QLabel *m_lblDot = nullptr;
  QLabel *m_lblLatency = nullptr;
  QMap<QString, double> m_latencies; // last round trip per connected client
  QPropertyAnimation *m_pulse = nullptr;
  QPushButton *m_btnUpdate = nullptr;
  bool m_encrypted = false;
  QString m_securityLevel;
  int m_connectionInterval = -1;
  QTimer *m_retryTimer = nullptr;
};
