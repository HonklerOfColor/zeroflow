/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QLine>
#include <QList>

class ComputerList;

/**
 * @brief A part of one computer's edge that leads to another computer.
 * Two computers are linked where their edges touch; the ranges are percent
 * of each computer's edge, as the server's "links" section expects them.
 */
struct ComputerLink
{
  enum class Side
  {
    Left,
    Right,
    Up,
    Down
  };

  int from = -1;
  int to = -1;
  Side side = Side::Left;
  double fromStart = 0;
  double fromEnd = 100;
  double toStart = 0;
  double toEnd = 100;
  QLine edge; // the shared edge, in arrangement coordinates

  [[nodiscard]] const char *sideName() const;
};

QList<ComputerLink> computeComputerLinks(const ComputerList &computers);
