/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QRect>
#include <QWidget>

class ComputerSetupModel;

/**
 * @brief Free arrangement of the computers, drawn to scale like the macOS display settings.
 * Computers are linked where their edges touch; dragging snaps edges together.
 * Dragging a computer out of the view hands it to the trash.
 */
class ComputerSetupView : public QWidget
{
  Q_OBJECT

public:
  explicit ComputerSetupView(QWidget *parent);
  void setModel(ComputerSetupModel *model);
  ComputerSetupModel *model() const
  {
    return m_model;
  }
  void reset();
  QSize sizeHint() const override;

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void mouseDoubleClickEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dragMoveEvent(QDragMoveEvent *event) override;
  void dropEvent(QDropEvent *event) override;

private:
  void updateTransform();
  QRectF toView(const QRect &r) const;
  QPoint toLayout(const QPointF &p) const;
  int computerAt(const QPointF &viewPos) const;
  QRect snapped(int index, QRect r) const;
  QRect withoutOverlap(int index, const QRect &r) const;
  void moveComputer(int index, const QRect &r);
  void dragOut(int index);
  void editComputer(int index);

  ComputerSetupModel *m_model = nullptr;
  int m_selected = -1;
  int m_dragIndex = -1;
  QPoint m_dragOffset; // press point inside the computer, layout units
  QRect m_dragStart;
  bool m_transformFrozen = false;
  double m_scale = 1;
  QPointF m_origin; // layout point drawn at the view's top-left
};
