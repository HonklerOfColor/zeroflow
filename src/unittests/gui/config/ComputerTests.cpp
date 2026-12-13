/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerTests.h"

#include "common/Settings.h"
#include "gui/config/Computer.h"
#include "gui/config/ComputerLinks.h"
#include "gui/config/ComputerList.h"
#include "gui/ComputerSetupModel.h"
#include "gui/widgets/ComputerSetupView.h"

void ComputerTests::initTestCase()
{
  QDir dir;
  QVERIFY(dir.mkpath(m_settingsPath));

  QFile oldSettings(m_settingsFile);
  if (oldSettings.exists())
    oldSettings.remove();

  Settings::setSettingsFile(m_settingsFile);
  Settings::setStateFile(m_stateFile);
}

void ComputerTests::basicFunctionality()
{
  Computer computer;
  QVERIFY(computer.isNull());

  computer.setName("stub");
  QVERIFY(!computer.isNull());

  computer.saveSettings(Settings::proxy());
  computer.loadSettings(Settings::proxy());
  QCOMPARE("stub", computer.name());
}

void ComputerTests::placesOldGridLayoutEdgeToEdge()
{
  // a layout saved before free placement: client left of the server in a 5 x 3 grid
  ComputerList computers(5);
  computers.resize(15);
  computers[7] = Computer("server");
  computers[7].markAsServer();
  computers[6] = Computer("client");

  computers.placeUnplaced();

  const QRect server = computers[7].geometry();
  const QRect client = computers[6].geometry();
  QVERIFY(!server.isEmpty());
  QCOMPARE(client.x() + client.width(), server.x());
  QCOMPARE(client.y(), server.y());

  const auto links = computeComputerLinks(computers);
  QCOMPARE(links.size(), 2);
  for (const auto &l : links) {
    QCOMPARE(l.fromStart, 0.0);
    QCOMPARE(l.fromEnd, 100.0);
    QCOMPARE(l.toStart, 0.0);
    QCOMPARE(l.toEnd, 100.0);
  }
}

void ComputerTests::linksOnlyTheTouchingPartOfAnEdge()
{
  ComputerList computers(5);
  computers.resize(15);
  computers[0] = Computer("big");
  computers[0].setGeometry(QRect(0, 0, 2000, 1000));
  computers[1] = Computer("small");
  computers[1].setGeometry(QRect(2000, 500, 1000, 1000)); // lower half of big's right edge
  computers[2] = Computer("apart");
  computers[2].setGeometry(QRect(5000, 0, 100, 100));

  const auto links = computeComputerLinks(computers);
  QCOMPARE(links.size(), 2);

  const auto &right = links[0].from == 0 ? links[0] : links[1];
  QCOMPARE(right.side, ComputerLink::Side::Right);
  QCOMPARE(right.to, 1);
  QCOMPARE(right.fromStart, 50.0);
  QCOMPARE(right.fromEnd, 100.0);
  QCOMPARE(right.toStart, 0.0);
  QCOMPARE(right.toEnd, 50.0);

  const auto &left = links[0].from == 1 ? links[0] : links[1];
  QCOMPARE(left.side, ComputerLink::Side::Left);
  QCOMPARE(left.fromStart, 0.0);
  QCOMPARE(left.fromEnd, 50.0);
  QCOMPARE(left.toStart, 50.0);
  QCOMPARE(left.toEnd, 100.0);
}

void ComputerTests::dragKeepsLinkAndNeverOverlaps()
{
  ComputerList computers(5);
  computers.resize(15);
  computers[0] = Computer("a");
  computers[0].setGeometry(QRect(0, 0, 1000, 1000));
  computers[1] = Computer("b");
  computers[1].setGeometry(QRect(1000, 0, 1000, 1000));

  ComputerSetupModel model(computers, 5, 3);
  ComputerSetupView view(nullptr);
  view.setModel(&model);
  view.resize(600, 300);
  view.show();
  QVERIFY(QTest::qWaitForWindowExposed(&view));

  // 600 x 300 view over 2000 x 1000 plus a quarter padding: 0.15 px per point, b's centre at (375, 150)
  QTest::mousePress(&view, Qt::LeftButton, {}, QPoint(375, 150));
  QTest::mouseMove(&view, QPoint(375, 180));
  QTest::mouseRelease(&view, Qt::LeftButton, {}, QPoint(375, 180));

  const QRect moved = computers[1].geometry();
  QCOMPARE(moved.x(), 1000); // still edge to edge, x snapped
  QVERIFY(std::abs(moved.y() - 200) <= 7);
  const auto links = computeComputerLinks(computers);
  QCOMPARE(links.size(), 2);

  // dropped on top of a, b is pushed out instead of covering it
  QTest::mousePress(&view, Qt::LeftButton, {}, QPoint(375, 180));
  QTest::mouseMove(&view, QPoint(220, 180));
  QTest::mouseRelease(&view, Qt::LeftButton, {}, QPoint(220, 180));
  QVERIFY(!computers[1].geometry().intersects(computers[0].geometry()));
  QVERIFY(!computeComputerLinks(computers).isEmpty());
}

void ComputerTests::resizeKeepsTheLinkedEdge()
{
  // a laptop left of the server reports its real, smaller screen
  ComputerList computers(5);
  computers.resize(15);
  computers[7] = Computer("server");
  computers[7].setGeometry(QRect(0, 0, 3360, 1890));
  computers[6] = Computer("air");
  computers[6].setGeometry(QRect(-3360, 0, 3360, 1890));

  computers.resizeComputer(6, QSize(1470, 956));

  QCOMPARE(computers[6].geometry(), QRect(-1470, 467, 1470, 956));
  QCOMPARE(computeComputerLinks(computers).size(), 2);
}

QTEST_MAIN(ComputerTests)
