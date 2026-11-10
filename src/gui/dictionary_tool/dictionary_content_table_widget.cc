// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "gui/dictionary_tool/dictionary_content_table_widget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QtGui>

#include "base/port.h"

namespace mozc::gui {

DictionaryContentTableWidget::DictionaryContentTableWidget(QWidget *parent)
    : QTableWidget(parent) {}

void DictionaryContentTableWidget::paintEvent(QPaintEvent *event) {
  // Keep a uniform viewport below the last entry — do not paint synthetic
  // alternating stripes into empty space.
  QTableView::paintEvent(event);

  // Continuous horizontal row separators across the full viewport width.
  // Per-cell QSS borders break at the POS column because ComboBoxDelegate
  // is a QItemDelegate (not QStyledItemDelegate), so it ignores ::item borders.
  if (rowCount() <= 0 || columnCount() <= 0 || model() == nullptr) {
    return;
  }

  QPainter painter(viewport());
  painter.setClipRect(event->rect());
  QPen pen(palette().color(QPalette::Mid));
  // Cosmetic 1px stays hairline on Retina; avoids fractional double borders.
  pen.setWidth(0);
  painter.setPen(pen);

  const int left = event->rect().left();
  const int right = event->rect().right();
  for (int row = 0; row < rowCount(); ++row) {
    const QRect cell = visualRect(model()->index(row, 0));
    if (!cell.isValid()) {
      continue;
    }
    const int y = cell.bottom();
    if (y < event->rect().top() || y > event->rect().bottom()) {
      continue;
    }
    painter.drawLine(left, y, right, y);
  }
}

void DictionaryContentTableWidget::mouseDoubleClickEvent(QMouseEvent *event) {
  QTableView::mouseDoubleClickEvent(event);

  // When empty area is double-clicked, emit a signal
  if constexpr (port::IsAppleBase()) {
    if (itemAt(event->pos()) == nullptr) {
      emit emptyAreaClicked();
    }
  }
}

void DictionaryContentTableWidget::focusInEvent(QFocusEvent *event) {
  // Find dialog temporarily sets a selection colour on this widget; clear
  // only that local override so the main-window theme remains intact.
  if (!styleSheet().isEmpty()) {
    setStyleSheet(QString());
  }
  QTableWidget::focusInEvent(event);
}

}  // namespace mozc::gui
