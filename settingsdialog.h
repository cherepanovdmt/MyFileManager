#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QWidget>
#include <QPoint>
#include <QVector>
#include "thememanager.h"

class QComboBox;
class QLineEdit;
class QPushButton;
class QSlider;
class QCheckBox;

class SettingsDialog : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct ColorCardWidgets {
        ThemeManager::ColorRole role;
        QWidget *previewDot = nullptr;
        QSlider *rSlider = nullptr;
        QSlider *gSlider = nullptr;
        QSlider *bSlider = nullptr;
        QSlider *aSlider = nullptr;
    };

    QWidget* buildColorCard(const QString &title, ThemeManager::ColorRole role);
    void syncUiFromTheme();
    void rebuildPresetsCombo();

    QPoint m_dragOffset;
    bool m_dragging = false;
    bool m_updatingUi = false;

    QCheckBox *m_userPresetToggle = nullptr;
    QComboBox *m_presetsCombo = nullptr;
    QPushButton *m_deletePresetBtn = nullptr;
    QCheckBox *m_darkModeToggle = nullptr;
    QLineEdit *m_presetNameEdit = nullptr;
    QPushButton *m_saveBtn = nullptr;

    QVector<ColorCardWidgets> m_cards;
};

#endif // SETTINGSDIALOG_H
