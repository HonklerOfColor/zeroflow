/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2021 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerList.h"
#include "ComputerLinks.h"

#include <QRect>

#include <algorithm>
#include <array>

namespace {

/**
 * @brief getNeightborIndexes returns indexes for server neighbors
 * @param serverIndex server index
 * @param width of the grid
 * @param size of the grid
 * @return indexes for server neighbors
 */
std::array<int, 8> getNeighborsIndexes(int serverIndex, int width, int size)
{
  const int UNSET = -1;
  const int LEFT = 0;
  const int RIGHT = 1;
  const int TOP = 2;
  const int BOTTOM = 3;
  const int TOP_LEFT = 4;
  const int TOP_RIGHT = 5;
  const int BOTTOM_RIGHT = 6;
  const int BOTTOM_LEFT = 7;

  std::array<int, 8> indexes = {UNSET};

  if (serverIndex >= 0 && serverIndex < size) {
    indexes[LEFT] = (serverIndex - 1) % width != width - 1 ? (serverIndex - 1) : UNSET;
    indexes[RIGHT] = (serverIndex + 1) % width != 0 ? (serverIndex + 1) : UNSET;
    indexes[TOP] = (serverIndex - width) >= 0 ? (serverIndex - width) : UNSET;
    indexes[BOTTOM] = (serverIndex + width) < size ? (serverIndex + width) : UNSET;
    indexes[TOP_LEFT] = (indexes[TOP] != UNSET && indexes[LEFT] != UNSET) ? indexes[TOP] - 1 : UNSET;
    indexes[TOP_RIGHT] = (indexes[TOP] != UNSET && indexes[RIGHT] != UNSET) ? indexes[TOP] + 1 : UNSET;
    indexes[BOTTOM_RIGHT] = (indexes[BOTTOM] != UNSET && indexes[RIGHT] != UNSET) ? indexes[BOTTOM] + 1 : UNSET;
    indexes[BOTTOM_LEFT] = (indexes[BOTTOM] != UNSET && indexes[LEFT] != UNSET) ? indexes[BOTTOM] - 1 : UNSET;
  }

  return indexes;
}

/**
 * @brief getServerIndex finds server and returns it's index
 * @param computers list to find server
 * @return server index
 */
int getServerIndex(const ComputerList &computers)
{
  int serverIndex = -1;

  for (int i = 0; i < computers.size(); ++i) {
    if (computers[i].isServer()) {
      serverIndex = i;
      break;
    }
  }

  return serverIndex;
}

} // namespace

ComputerList::ComputerList(int width) : QList<Computer>(), m_width(width)
{
}

void ComputerList::addComputerByPriority(const Computer &newComputer)
{
  int serverIndex = getServerIndex(*this);
  auto indexes = getNeighborsIndexes(serverIndex, m_width, static_cast<int>(size()));

  bool isAdded = false;
  for (const auto &index : indexes) {
    if (index >= 0 && index < size()) {
      auto &computer = operator[](index);
      if (computer.isNull()) {
        computer = newComputer;
        isAdded = true;
        break;
      }
    }
  }

  if (!isAdded) {
    addComputerToFirstEmpty(newComputer);
  }
}

void ComputerList::addComputerToFirstEmpty(const Computer &newComputer)
{
  for (int i = 0; i < size(); ++i) {
    auto &computer = operator[](i);
    if (computer.isNull()) {
      computer = newComputer;
      break;
    }
  }
}

void ComputerList::placeUnplaced()
{
  const auto overlapsAny = [this](const QRect &r) {
    return std::ranges::any_of(*this, [&r](const Computer &c) { return c.isPlaced() && c.geometry().intersects(r); });
  };

  // try to put one unplaced computer next to a placed grid neighbour, centred on the shared edge
  const auto placeNextToNeighbour = [&, this]() {
    for (int i = 0; i < size(); ++i) {
      auto &computer = operator[](i);
      if (computer.isNull() || computer.isPlaced())
        continue;
      const QSize s = Computer::defaultSize();
      const auto n = getNeighborsIndexes(i, m_width, static_cast<int>(size()));
      for (int dir = 0; dir < 4; ++dir) { // left, right, top, bottom
        if (n[dir] < 0 || !at(n[dir]).isPlaced())
          continue;
        const QRect o = at(n[dir]).geometry();
        QRect r(QPoint(), s);
        if (dir == 0)
          r.moveTopLeft({o.x() + o.width(), o.y() + (o.height() - s.height()) / 2});
        else if (dir == 1)
          r.moveTopLeft({o.x() - s.width(), o.y() + (o.height() - s.height()) / 2});
        else if (dir == 2)
          r.moveTopLeft({o.x() + (o.width() - s.width()) / 2, o.y() + o.height()});
        else
          r.moveTopLeft({o.x() + (o.width() - s.width()) / 2, o.y() - s.height()});
        if (!overlapsAny(r)) {
          computer.setGeometry(r);
          return true;
        }
      }
    }
    return false;
  };

  const auto unplaced = [](const Computer &c) { return !c.isNull() && !c.isPlaced(); };
  while (std::ranges::any_of(*this, unplaced)) {
    if (placeNextToNeighbour())
      continue;
    // nothing placed next to it: start with the server, then go right of everything placed
    auto it = std::ranges::find_if(*this, [&](const Computer &c) { return unplaced(c) && c.isServer(); });
    if (it == end())
      it = std::ranges::find_if(*this, unplaced);
    QRect bounds;
    for (const auto &c : std::as_const(*this))
      if (c.isPlaced())
        bounds |= c.geometry();
    const QPoint topLeft = bounds.isNull() ? QPoint() : QPoint(bounds.x() + bounds.width(), bounds.y());
    it->setGeometry(QRect(topLeft, Computer::defaultSize()));
  }
}

QRect ComputerList::freeRectFor(int index, const QRect &r) const
{
  const auto overlaps = [&](const QRect &candidate) {
    for (int j = 0; j < size(); ++j)
      if (j != index && !at(j).isNull() && at(j).isPlaced() && at(j).geometry().intersects(candidate))
        return true;
    return false;
  };

  if (!overlaps(r))
    return r;

  QList<QRect> candidates;
  for (int j = 0; j < size(); ++j) {
    if (j == index || at(j).isNull() || !at(j).isPlaced())
      continue;
    const QRect o = at(j).geometry();
    if (!o.intersects(r))
      continue;
    candidates << r.translated(o.x() + o.width() - r.x(), 0) << r.translated(o.x() - r.width() - r.x(), 0)
               << r.translated(0, o.y() + o.height() - r.y()) << r.translated(0, o.y() - r.height() - r.y());
  }
  std::ranges::sort(candidates, {}, [&r](const QRect &c) { return (c.topLeft() - r.topLeft()).manhattanLength(); });
  for (const auto &c : std::as_const(candidates))
    if (!overlaps(c))
      return c;
  return {};
}

void ComputerList::resizeComputer(int index, const QSize &newSize)
{
  const QRect before = at(index).geometry();
  if (newSize == before.size())
    return;

  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;
  for (const auto &l : computeComputerLinks(*this)) {
    if (l.from != index)
      continue;
    left |= l.side == ComputerLink::Side::Left;
    right |= l.side == ComputerLink::Side::Right;
    up |= l.side == ComputerLink::Side::Up;
    down |= l.side == ComputerLink::Side::Down;
  }

  const int x = (right && !left) ? before.x() + before.width() - newSize.width() : before.x();
  int y = before.y() + (before.height() - newSize.height()) / 2;
  if (up)
    y = before.y();
  else if (down)
    y = before.y() + before.height() - newSize.height();
  const QRect resized(QPoint(x, y), newSize);
  const QRect free = freeRectFor(index, resized);
  operator[](index).setGeometry(free.isEmpty() ? resized : free);
}

bool ComputerList::operator==(const ComputerList &sc) const
{
  return m_width == sc.m_width && QList::operator==(sc);
}
