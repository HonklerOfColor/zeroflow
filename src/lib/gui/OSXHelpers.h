/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2015 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QString>

#include <functional>

void requestOSXNotificationPermission();
bool isOSXDevelopmentBuild();
bool showOSXNotification(const QString &title, const QString &body);
bool isOSXInterfaceStyleDark();
void forceAppActive();
void macOSNativeHide();
class QMenu;
// two screens joined by a dashed line, lit green, yellow or red by latency; gray (template) when latencyMs < 0
void setMenuBarStatus(QMenu *menu, double latencyMs, const QString &toolTip);
void installQuitHandler(std::function<bool()> shouldQuit);
