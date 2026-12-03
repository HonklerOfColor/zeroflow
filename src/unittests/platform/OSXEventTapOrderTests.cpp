/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "OSXEventTapOrderTests.h"

#include "platform/OSXComputer.h"

namespace {

const pid_t s_self = 100;
const pid_t s_other = 200;
const CGEventMask s_motion = CGEventMaskBit(kCGEventMouseMoved);

CGEventTapInformation tap(
    pid_t pid, CGEventMask mask = s_motion, CGEventTapLocation point = kCGHIDEventTap,
    CGEventTapOptions options = kCGEventTapOptionDefault, bool enabled = true
)
{
  CGEventTapInformation info = {};
  info.tappingProcess = pid;
  info.eventsOfInterest = mask;
  info.tapPoint = point;
  info.options = options;
  info.enabled = enabled;
  return info;
}

} // namespace

void OSXEventTapOrderTests::oursFirst()
{
  const CGEventTapInformation taps[] = {tap(s_self), tap(s_other)};
  QVERIFY(!OSXComputer::isBehindAnotherTap(taps, 2, s_self));
  QVERIFY(!OSXComputer::isBehindAnotherTap(nullptr, 0, s_self));
}

void OSXEventTapOrderTests::motionTapAhead()
{
  const CGEventTapInformation taps[] = {tap(s_other), tap(s_self)};
  QVERIFY(OSXComputer::isBehindAnotherTap(taps, 2, s_self));

  const CGEventTapInformation dragOnly[] = {tap(s_other, CGEventMaskBit(kCGEventLeftMouseDragged)), tap(s_self)};
  QVERIFY(OSXComputer::isBehindAnotherTap(dragOnly, 2, s_self));
}

void OSXEventTapOrderTests::harmlessTapsAhead()
{
  // none of these holds up a mouse move on its way to our tap
  const CGEventTapInformation taps[] = {
      tap(s_other, s_motion, kCGHIDEventTap, kCGEventTapOptionListenOnly),
      tap(s_other, CGEventMaskBit(kCGEventNull)),
      tap(s_other, s_motion, kCGSessionEventTap),
      tap(s_other, s_motion, kCGHIDEventTap, kCGEventTapOptionDefault, false),
      tap(s_self),
      tap(s_other),
  };
  QVERIFY(!OSXComputer::isBehindAnotherTap(taps, 6, s_self));
}

QTEST_MAIN(OSXEventTapOrderTests)
