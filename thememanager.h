#ifndef THEMEMANAGER_H
#define THEMEMANAGER_H

#include <QObject>
#include <QColor>
#include <QString>
#include <QMap>
#include <QStringList>

struct ThemeConfig {
    QColor header;
    QColor statusBar;
    QColor navigation;
    QColor workspace;
    QColor contour;
    QColor background;
    bool isDarkText = false; // false = тёмный текст (для Light), true = светлый текст (для Dark)
};

class ThemeManager : public QObject
{
    Q_OBJECT
public:
    static ThemeManager* instance();

    const ThemeConfig& current() const { return m_current; }
    QString currentPresetName() const { return m_currentPresetName; }
    bool isUserPresetsEnabled() const { return m_userPresetsEnabled; }
    bool isDarkMode() const { return m_isDarkMode; }

    QStringList userPresetNames() const;
    bool isBuiltInPreset(const QString &name) const;

    // Управление режимами и пресетами
    void setUserPresetsEnabled(bool enabled);
    void setDarkMode(bool dark);
    void applyPreset(const QString &name);
    void saveUserPreset(const QString &name);
    void deleteUserPreset(const QString &name);

    // Обновление отдельного цвета в реальном времени (при движении слайдеров)
    enum ColorRole {
        Header,
        StatusBar,
        Navigation,
        Workspace,
        Contour,
        Background
    };
    void setRoleColor(ColorRole role, const QColor &color);
    QColor roleColor(ColorRole role) const;

    static ThemeConfig builtInLight();
    static ThemeConfig builtInDark();

signals:
    void themeChanged();
    void presetsListChanged();

private:
    explicit ThemeManager(QObject *parent = nullptr);
    void loadFromSettings();
    void saveStateToSettings();

    ThemeConfig m_current;
    QString m_currentPresetName;
    bool m_userPresetsEnabled = false;
    bool m_isDarkMode = false;
    QMap<QString, ThemeConfig> m_userPresets;
};

#endif // THEMEMANAGER_H
