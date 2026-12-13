/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerSetupView.h"

#include "ComputerSetupModel.h"
#include "dialogs/ComputerSettingsDialog.h"
#include "gui/config/ComputerLinks.h"

#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace {
// fixed colours: the app's style sheet leaves Highlight and ButtonText too dark to read on the canvas
const QColor kLinkColor(0x34, 0xc7, 0x59);
const QColor kSelectedColor(0x0a, 0x84, 0xff);
const QColor kUnlinkedColor(0xe0, 0x4b, 0x3c);
constexpr double kSnapPixels = 10; // snap distance on screen, independent of zoom
constexpr int kNudge = 10;         // arrow key step in screen points, shift for ten times that
} // namespace

ComputerSetupView::ComputerSetupView(QWidget *parent) : QWidget(parent)
{
  setAcceptDrops(true);
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(400, 220);
}

void ComputerSetupView::setModel(ComputerSetupModel *model)
{
  if (m_model)
    disconnect(m_model, nullptr, this, nullptr);
  m_model = model;
  connect(m_model, &ComputerSetupModel::computersChanged, this, qOverload<>(&QWidget::update));
  reset();
}

void ComputerSetupView::reset()
{
  m_selected = -1;
  m_dragIndex = -1;
  m_transformFrozen = false;
  update();
}

QSize ComputerSetupView::sizeHint() const
{
  return {640, 320};
}

void ComputerSetupView::updateTransform()
{
  if (m_transformFrozen || !m_model)
    return;

  QRect bounds;
  for (const auto &c : std::as_const(m_model->m_computers))
    if (!c.isNull() && c.isPlaced())
      bounds |= c.geometry();
  if (bounds.isEmpty())
    bounds = QRect(QPoint(), Computer::defaultSize());

  // room around the arrangement to drag computers into
  const double pad = std::max(bounds.width(), bounds.height()) * 0.25;
  const QRectF area = QRectF(bounds).adjusted(-pad, -pad, pad, pad);
  m_scale = std::min(width() / area.width(), height() / area.height());
  m_origin = area.center() - QPointF(width(), height()) / (2 * m_scale);
}

QRectF ComputerSetupView::toView(const QRect &r) const
{
  return {(r.x() - m_origin.x()) * m_scale, (r.y() - m_origin.y()) * m_scale, r.width() * m_scale,
          r.height() * m_scale};
}

QPoint ComputerSetupView::toLayout(const QPointF &p) const
{
  return (p / m_scale + m_origin).toPoint();
}

int ComputerSetupView::computerAt(const QPointF &viewPos) const
{
  const auto &computers = m_model->m_computers;
  for (int i = 0; i < computers.size(); ++i)
    if (!computers[i].isNull() && computers[i].isPlaced() && toView(computers[i].geometry()).contains(viewPos))
      return i;
  return -1;
}

QRect ComputerSetupView::snapped(int index, QRect r) const
{
  const double limit = kSnapPixels / m_scale;
  double bestX = limit;
  double bestY = limit;
  int x = r.x();
  int y = r.y();

  const auto &computers = m_model->m_computers;
  for (int j = 0; j < computers.size(); ++j) {
    if (j == index || computers[j].isNull() || !computers[j].isPlaced())
      continue;
    const QRect o = computers[j].geometry();
    // edges that meet, then edges and centres that line up
    for (int cx : {o.x() - r.width(), o.x() + o.width(), o.x(), o.x() + o.width() - r.width(),
                   o.x() + (o.width() - r.width()) / 2}) {
      if (std::abs(cx - r.x()) < bestX) {
        bestX = std::abs(cx - r.x());
        x = cx;
      }
    }
    for (int cy : {o.y() - r.height(), o.y() + o.height(), o.y(), o.y() + o.height() - r.height(),
                   o.y() + (o.height() - r.height()) / 2}) {
      if (std::abs(cy - r.y()) < bestY) {
        bestY = std::abs(cy - r.y());
        y = cy;
      }
    }
  }
  r.moveTopLeft({x, y});
  return r;
}

QRect ComputerSetupView::withoutOverlap(int index, const QRect &r) const
{
  return m_model->m_computers.freeRectFor(index, r);
}

void ComputerSetupView::moveComputer(int index, const QRect &r)
{
  auto &computer = m_model->m_computers[index];
  if (r.isEmpty() || computer.geometry() == r)
    return;
  computer.setGeometry(r);
  Q_EMIT m_model->computersChanged();
}

void ComputerSetupView::paintEvent(QPaintEvent *)
{
  if (!m_model)
    return;
  updateTransform();

  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);

  const auto &computers = m_model->m_computers;
  const auto links = computeComputerLinks(computers);
  const QColor text = palette().color(QPalette::Text);
  const QColor faint = palette().color(QPalette::PlaceholderText);
  QColor fill = text;
  fill.setAlpha(30); // a little lighter than the canvas in dark mode, darker in light mode

  p.setPen(QPen(palette().color(QPalette::Mid), 1));
  p.setBrush(palette().color(QPalette::Base));
  p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

  int placed = 0;
  for (const auto &c : computers)
    placed += !c.isNull() && c.isPlaced();

  for (int i = 0; i < computers.size(); ++i) {
    const auto &c = computers[i];
    if (c.isNull() || !c.isPlaced())
      continue;
    const QRectF r = toView(c.geometry()).adjusted(1.5, 1.5, -1.5, -1.5);
    const bool linked = std::ranges::any_of(links, [i](const ComputerLink &l) { return l.from == i; });

    p.setBrush(fill);
    if (i == m_selected)
      p.setPen(QPen(kSelectedColor, 2.5));
    else if (!linked && placed > 1)
      p.setPen(QPen(kUnlinkedColor, 1.5, Qt::DashLine));
    else
      p.setPen(QPen(palette().color(QPalette::Mid), 1));
    p.drawRoundedRect(r, 5, 5);

    if (c.isServer()) {
      // a menu bar marks the computer whose keyboard and mouse are shared, as macOS marks the main display
      QPainterPath clip;
      clip.addRoundedRect(r, 5, 5);
      p.save();
      p.setClipPath(clip);
      p.fillRect(QRectF(r.x(), r.y(), r.width(), std::max(4.0, r.height() * 0.06)), text);
      p.restore();
    }

    QFont nameFont = font();
    nameFont.setBold(true);
    p.setFont(nameFont);
    p.setPen(text);
    const QRectF textArea = r.adjusted(6, 6, -6, -6);
    const QString name = QFontMetrics(nameFont).elidedText(c.name(), Qt::ElideMiddle, int(textArea.width()));
    p.drawText(textArea, Qt::AlignCenter, name);

    QFont small = font();
    small.setPointSizeF(font().pointSizeF() * 0.85);
    p.setFont(small);
    p.setPen(faint);
    const QString size = QStringLiteral("%1 × %2").arg(c.geometry().width()).arg(c.geometry().height());
    const QRectF below = textArea.translated(0, QFontMetrics(nameFont).height());
    if (below.height() > 2 * QFontMetrics(small).height())
      p.drawText(below, Qt::AlignCenter, size);
  }

  // where the mouse can pass from one computer to the other
  p.setPen(QPen(kLinkColor, 4, Qt::SolidLine, Qt::RoundCap));
  for (const auto &l : links) {
    if (l.from > l.to)
      continue; // each shared edge once
    const QPointF a((l.edge.x1() - m_origin.x()) * m_scale, (l.edge.y1() - m_origin.y()) * m_scale);
    const QPointF b((l.edge.x2() - m_origin.x()) * m_scale, (l.edge.y2() - m_origin.y()) * m_scale);
    const QPointF inset = (l.edge.x1() == l.edge.x2()) ? QPointF(0, 3) : QPointF(3, 0);
    p.drawLine(a + inset, b - inset);
  }

  QFont hint = font();
  hint.setPointSizeF(font().pointSizeF() * 0.85);
  p.setFont(hint);
  p.setPen(faint);
  p.drawText(
      QRectF(rect()).adjusted(10, 0, -10, -6), Qt::AlignBottom | Qt::AlignHCenter,
      tr("Touching edges are linked. Double-click to edit or resize, arrow keys to nudge.")
  );
}

void ComputerSetupView::mousePressEvent(QMouseEvent *event)
{
  if (event->button() != Qt::LeftButton || !m_model)
    return;
  updateTransform();
  m_selected = computerAt(event->position());
  if (m_selected >= 0) {
    m_dragIndex = m_selected;
    m_dragStart = m_model->m_computers[m_selected].geometry();
    m_dragOffset = toLayout(event->position()) - m_dragStart.topLeft();
    m_transformFrozen = true;
  }
  update();
}

void ComputerSetupView::mouseMoveEvent(QMouseEvent *event)
{
  if (m_dragIndex < 0)
    return;
  if (!rect().contains(event->position().toPoint())) {
    dragOut(m_dragIndex);
    return;
  }
  QRect r = m_dragStart;
  r.moveTopLeft(toLayout(event->position()) - m_dragOffset);
  m_model->m_computers[m_dragIndex].setGeometry(snapped(m_dragIndex, r));
  update();
}

void ComputerSetupView::mouseReleaseEvent(QMouseEvent *)
{
  if (m_dragIndex < 0)
    return;
  const int index = m_dragIndex;
  m_dragIndex = -1;
  m_transformFrozen = false;

  auto &computer = m_model->m_computers[index];
  const QRect target = withoutOverlap(index, computer.geometry());
  computer.setGeometry(m_dragStart);
  moveComputer(index, target);
  update();
}

void ComputerSetupView::dragOut(int index)
{
  auto &computers = m_model->m_computers;
  computers[index].setGeometry(m_dragStart);
  m_dragIndex = -1;
  m_transformFrozen = false;
  update();

  QByteArray data;
  QDataStream stream(&data, QIODevice::WriteOnly);
  stream << index % m_model->columnCount() << index / m_model->columnCount() << computers[index];
  auto *mime = new QMimeData;
  mime->setData(ComputerSetupModel::mimeType(), data);

  auto *drag = new QDrag(this);
  drag->setMimeData(mime);
  drag->setPixmap(computers[index].pixmap());
  drag->setHotSpot(QPoint(computers[index].pixmap().width() / 2, computers[index].pixmap().height() / 2));
  // a drop back onto this view moves the computer in dropEvent; anywhere else that takes it is the trash
  if (drag->exec(Qt::MoveAction) == Qt::MoveAction && drag->target() != this) {
    computers[index] = Computer();
    m_selected = -1;
    Q_EMIT m_model->computersChanged();
  }
}

void ComputerSetupView::editComputer(int index)
{
  auto &computers = m_model->m_computers;
  const QRect before = computers[index].geometry();

  ComputerSettingsDialog dlg(this, &computers[index], &computers);
  dlg.exec();

  // the dialog only changes the size; resize from the old place so the computer stays linked
  const QSize size = computers[index].geometry().size();
  computers[index].setGeometry(before);
  computers.resizeComputer(index, size);
  Q_EMIT m_model->computersChanged();
}

void ComputerSetupView::mouseDoubleClickEvent(QMouseEvent *event)
{
  if (event->button() != Qt::LeftButton || !m_model)
    return;
  m_dragIndex = -1;
  m_transformFrozen = false;
  if (const int index = computerAt(event->position()); index >= 0)
    editComputer(index);
}

void ComputerSetupView::keyPressEvent(QKeyEvent *event)
{
  if (!m_model || m_selected < 0 || m_model->m_computers[m_selected].isNull()) {
    QWidget::keyPressEvent(event);
    return;
  }

  const int step = event->modifiers() & Qt::ShiftModifier ? 10 * kNudge : kNudge;
  QPoint delta;
  switch (event->key()) {
  case Qt::Key_Left:
    delta = {-step, 0};
    break;
  case Qt::Key_Right:
    delta = {step, 0};
    break;
  case Qt::Key_Up:
    delta = {0, -step};
    break;
  case Qt::Key_Down:
    delta = {0, step};
    break;
  case Qt::Key_Return:
  case Qt::Key_Enter:
    editComputer(m_selected);
    return;
  default:
    QWidget::keyPressEvent(event);
    return;
  }

  const QRect r = m_model->m_computers[m_selected].geometry().translated(delta);
  if (withoutOverlap(m_selected, r) == r)
    moveComputer(m_selected, r);
}

void ComputerSetupView::dragEnterEvent(QDragEnterEvent *event)
{
  if (event->mimeData()->hasFormat(ComputerSetupModel::mimeType()))
    event->acceptProposedAction();
  else
    event->ignore();
}

void ComputerSetupView::dragMoveEvent(QDragMoveEvent *event)
{
  if (event->mimeData()->hasFormat(ComputerSetupModel::mimeType()))
    event->acceptProposedAction();
  else
    event->ignore();
}

void ComputerSetupView::dropEvent(QDropEvent *event)
{
  if (!m_model || !event->mimeData()->hasFormat(ComputerSetupModel::mimeType())) {
    event->ignore();
    return;
  }

  QByteArray data = event->mimeData()->data(ComputerSetupModel::mimeType());
  QDataStream stream(&data, QIODevice::ReadOnly);
  int column = -1;
  int row = -1;
  Computer dropped;
  stream >> column >> row >> dropped;

  auto &computers = m_model->m_computers;
  int index = -1;
  QRect r;
  if (event->source() == this && column >= 0 && row >= 0) {
    index = row * m_model->columnCount() + column;
    r = QRect(toLayout(event->position()) - m_dragOffset, computers[index].geometry().size());
  } else {
    // a new computer from the "new computer" icon takes the first free slot
    const auto it = std::ranges::find_if(computers, [](const Computer &c) { return c.isNull(); });
    if (it == computers.end()) {
      event->ignore();
      return;
    }
    index = static_cast<int>(it - computers.begin());
    dropped.setGeometry({});
    computers[index] = dropped;
    const QSize size = Computer::defaultSize();
    r = QRect(toLayout(event->position()) - QPoint(size.width() / 2, size.height() / 2), size);
  }

  const QRect target = withoutOverlap(index, snapped(index, r));
  if (!target.isEmpty())
    computers[index].setGeometry(target);
  computers.placeUnplaced(); // a new computer that found no free spot still gets one
  m_selected = index;

  event->setDropAction(event->source() == this ? Qt::MoveAction : event->proposedAction());
  event->accept();
  Q_EMIT m_model->computersChanged();
}
