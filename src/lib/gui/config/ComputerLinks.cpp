/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLinks.h"

#include "ComputerList.h"

#include <cmath>

namespace {

// the view snaps edges together, this only forgives rounding
constexpr int kTouchTolerance = 2;

// two decimals, so neighbours sharing one edge get exactly the same boundary value
double percent(int offset, int length)
{
  return std::round(10000.0 * offset / length) / 100.0;
}

} // namespace

const char *ComputerLink::sideName() const
{
  switch (side) {
  case Side::Left:
    return "left";
  case Side::Right:
    return "right";
  case Side::Up:
    return "up";
  case Side::Down:
    return "down";
  }
  return "";
}

QList<ComputerLink> computeComputerLinks(const ComputerList &computers)
{
  QList<ComputerLink> links;

  for (int i = 0; i < computers.size(); ++i) {
    const auto &a = computers[i];
    if (a.isNull() || !a.isPlaced())
      continue;
    const QRect ra = a.geometry();

    for (int j = 0; j < computers.size(); ++j) {
      const auto &b = computers[j];
      if (i == j || b.isNull() || !b.isPlaced())
        continue;
      const QRect rb = b.geometry();

      // QRect::right() is one short of the edge, so use x + width throughout
      const auto addLink = [&](ComputerLink::Side side, bool vertical) {
        const int aStart = vertical ? ra.y() : ra.x();
        const int aLen = vertical ? ra.height() : ra.width();
        const int bStart = vertical ? rb.y() : rb.x();
        const int bLen = vertical ? rb.height() : rb.width();
        const int start = std::max(aStart, bStart);
        const int end = std::min(aStart + aLen, bStart + bLen);
        if (end <= start)
          return;

        ComputerLink link{i, j, side};
        link.fromStart = percent(start - aStart, aLen);
        link.fromEnd = percent(end - aStart, aLen);
        link.toStart = percent(start - bStart, bLen);
        link.toEnd = percent(end - bStart, bLen);
        // a sliver too thin to survive rounding would be an invalid interval for the server
        if (link.fromStart >= link.fromEnd || link.toStart >= link.toEnd)
          return;

        int at = 0;
        switch (side) {
        case ComputerLink::Side::Right:
          at = ra.x() + ra.width();
          break;
        case ComputerLink::Side::Left:
          at = ra.x();
          break;
        case ComputerLink::Side::Down:
          at = ra.y() + ra.height();
          break;
        case ComputerLink::Side::Up:
          at = ra.y();
          break;
        }
        link.edge = vertical ? QLine(at, start, at, end) : QLine(start, at, end, at);
        links.append(link);
      };

      if (std::abs(rb.x() - (ra.x() + ra.width())) <= kTouchTolerance)
        addLink(ComputerLink::Side::Right, true);
      if (std::abs(ra.x() - (rb.x() + rb.width())) <= kTouchTolerance)
        addLink(ComputerLink::Side::Left, true);
      if (std::abs(rb.y() - (ra.y() + ra.height())) <= kTouchTolerance)
        addLink(ComputerLink::Side::Down, false);
      if (std::abs(ra.y() - (rb.y() + rb.height())) <= kTouchTolerance)
        addLink(ComputerLink::Side::Up, false);
    }
  }

  return links;
}
