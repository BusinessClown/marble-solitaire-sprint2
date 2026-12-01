#include "checkable_combo_box.h"

#include <QAbstractItemView>
#include <QEvent>
#include <QModelIndex>
#include <QMouseEvent>
#include <QObject>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QVariant>
#include <QWidget>

namespace {

// Extra width, in pixels, beyond the check box itself that still counts as a
// click on the check box.
constexpr int kCheckPadding = 8;

}  // namespace

CheckableComboBox::CheckableComboBox(QWidget* parent) : QComboBox(parent) {
    model_ = new QStandardItemModel(this);
    setModel(model_);

    // The default delegate of some styles draws a check mark for the current
    // item only. This one draws each row's own check box.
    setItemDelegate(new QStyledItemDelegate(this));

    // Clicks in the pop-up list go to its viewport, so that is where they are
    // intercepted.
    view()->viewport()->installEventFilter(this);
}

void CheckableComboBox::AddCheckableItem(const QString& text,
                                         const QString& id) {
    auto* item = new QStandardItem(text);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                   Qt::ItemIsUserCheckable);
    item->setData(static_cast<int>(Qt::Unchecked), Qt::CheckStateRole);
    item->setData(id, Qt::UserRole);
    model_->appendRow(item);
}

QString CheckableComboBox::CurrentId() const {
    return currentData(Qt::UserRole).toString();
}

QStringList CheckableComboBox::CheckedIds() const {
    QStringList ids;
    for (int row = 0; row < model_->rowCount(); ++row) {
        const QStandardItem* item = model_->item(row);
        if (item->checkState() == Qt::Checked) {
            ids.append(item->data(Qt::UserRole).toString());
        }
    }
    return ids;
}

bool CheckableComboBox::eventFilter(QObject* watched, QEvent* event) {
    if (watched != view()->viewport() ||
        event->type() != QEvent::MouseButtonRelease) {
        return QComboBox::eventFilter(watched, event);
    }

    const auto* mouse = static_cast<QMouseEvent*>(event);
    const QModelIndex index = view()->indexAt(mouse->pos());
    if (!index.isValid()) {
        return QComboBox::eventFilter(watched, event);
    }

    // Only a click on the check box toggles it. A click elsewhere on the row
    // falls through and selects the row as usual.
    const int check_width =
        style()->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, view()) +
        kCheckPadding;
    if (mouse->pos().x() - view()->visualRect(index).left() > check_width) {
        return QComboBox::eventFilter(watched, event);
    }

    const bool is_checked =
        index.data(Qt::CheckStateRole).toInt() == static_cast<int>(Qt::Checked);
    model_->setData(
        index, static_cast<int>(is_checked ? Qt::Unchecked : Qt::Checked),
        Qt::CheckStateRole);
    return true;  // Consumed, so the list stays open.
}