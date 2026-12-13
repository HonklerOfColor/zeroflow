/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2021 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "Computer.h"

#include <QRect>

class ComputerList : public QList<Computer>
{
  int m_width = 5;

public:
  explicit ComputerList(int width = 5);

  /**
   * @brief addComputerByPriority adds a new computer according to the following
   * priority: 1.left side of the server 2.right side of the server 3.top 4.down
   * 5.top left-hand diagonally
   * 6.top right-hand diagonally
   * 7.bottom right-hand diagonally
   * 8.bottom left-hand diagonally
   * 9.In case all places from the list have already booked, place in any spare
   * place
   * @param newComputer
   */
  void addComputerByPriority(const Computer &newComputer);

  /**
   * @brief addComputerToFirstEmpty adds computer into the first empty place
   * @param newComputer
   */
  void addComputerToFirstEmpty(const Computer &newComputer);

  /**
   * @brief placeUnplaced gives every computer without a position one: next to a
   * placed grid neighbour, so layouts saved before free placement keep their shape,
   * otherwise to the right of everything placed.
   */
  void placeUnplaced();

  /**
   * @brief freeRectFor returns r, or r pushed the shortest way out of the computers it
   * covers; an empty rect when there is no free spot nearby.
   */
  QRect freeRectFor(int index, const QRect &r) const;

  /**
   * @brief resizeComputer gives a computer a new size, growing away from its linked
   * neighbours so it stays linked.
   */
  void resizeComputer(int index, const QSize &size);

  /**
   * @brief Returns true if computers are equal
   * @param sc
   */
  bool operator==(const ComputerList &sc) const;
};
