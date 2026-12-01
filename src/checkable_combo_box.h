#ifndef MARBLE_SOLITAIRE_SRC_CHECKABLE_COMBO_BOX_H_
#define MARBLE_SOLITAIRE_SRC_CHECKABLE_COMBO_BOX_H_

#include <QComboBox>
#include <QString>
#include <QStringList>

class QEvent;
class QObject;
class QStandardItemModel;
class QWidget;

// A drop-down list in which every row has a check box. Clicking a row's name
// makes it the current item, like any combo box. Clicking its check box
// toggles the check and keeps the list open, so several rows can be ticked in
// one visit. Each row also carries an id string for the caller's use.
//
// Note that eventFilter() keeps Qt's lowerCamelCase spelling because it
// overrides a virtual function declared by QObject.
class CheckableComboBox : public QComboBox {
    Q_OBJECT

public:
    explicit CheckableComboBox(QWidget* parent = nullptr);

    // Adds an unchecked row showing `text` that carries `id`.
    void AddCheckableItem(const QString& text, const QString& id);

    // The id of the current row, or an empty string if there are no rows.
    QString CurrentId() const;

    // The ids of every checked row, in list order.
    QStringList CheckedIds() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QStandardItemModel* model_ = nullptr;
};

#endif  // MARBLE_SOLITAIRE_SRC_CHECKABLE_COMBO_BOX_H_