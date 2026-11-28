#include "thememanager.h"
#include <QSettings>
#include <QCoreApplication>

ThemeManager* ThemeManager::instance()
{
    static ThemeManager *inst = new ThemeManager(qApp);
    return inst;
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
    m_current = builtInLight();
    m_currentPresetName = "Light";
    loadFromSettings();
}

ThemeConfig ThemeManager::builtInLight()
{
    ThemeConfig c;
    c.header     = QColor(246, 247, 250, 210);
    c.statusBar  = QColor(244, 245, 248, 210);
    c.navigation = QColor(248, 249, 252, 185);
    c.workspace  = QColor(255, 255, 255, 225);
    c.contour    = QColor(180, 185, 195, 130);
    c.background = QColor(236, 239, 245, 175);
    c.isDarkText = false;
    return c;
}

ThemeConfig ThemeManager::builtInDark()
{
    ThemeConfig c;
    c.header     = QColor(32, 34, 40, 220);
    c.statusBar  = QColor(28, 30, 36, 220);
    c.navigation = QColor(36, 38, 46, 200);
    c.workspace  = QColor(26, 28, 34, 230);
    c.contour    = QColor(85, 90, 105, 130);
    c.background = QColor(20, 22, 27, 195);
    c.isDarkText = true;
    return c;
}

QStringList ThemeManager::userPresetNames() const
{
    return m_userPresets.keys();
}

bool ThemeManager::isBuiltInPreset(const QString &name) const
{
    return name == "Light" || name == "Dark";
}

void ThemeManager::setUserPresetsEnabled(bool enabled)
{
    if (m_userPresetsEnabled == enabled) return;
    m_userPresetsEnabled = enabled;

    if (!m_userPresetsEnabled) {
        m_current = m_isDarkMode ? builtInDark() : builtInLight();
        m_currentPresetName = m_isDarkMode ? "Dark" : "Light";
    } else if (!m_userPresets.isEmpty()) {
        QString first = m_userPresets.firstKey();
        if (m_userPresets.contains(m_currentPresetName)) {
            first = m_currentPresetName;
        }
        m_currentPresetName = first;
        m_current = m_userPresets.value(first);
    }

    saveStateToSettings();
    emit themeChanged();
}

void ThemeManager::setDarkMode(bool dark)
{
    m_isDarkMode = dark;
    m_userPresetsEnabled = false;
    m_currentPresetName = dark ? "Dark" : "Light";
    m_current = dark ? builtInDark() : builtInLight();

    saveStateToSettings();
    emit themeChanged();
}

void ThemeManager::applyPreset(const QString &name)
{
    if (name == "Light") {
        setDarkMode(false);
        return;
    }
    if (name == "Dark") {
        setDarkMode(true);
        return;
    }
    if (m_userPresets.contains(name)) {
        m_userPresetsEnabled = true;
        m_currentPresetName = name;
        m_current = m_userPresets.value(name);
        saveStateToSettings();
        emit themeChanged();
    }
}

void ThemeManager::saveUserPreset(const QString &name)
{
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || isBuiltInPreset(trimmed)) return;

    // Автоматически определяем цвет текста по яркости рабочей области
    int luma = qGray(m_current.workspace.rgb());
    m_current.isDarkText = (luma < 128);

    m_userPresets.insert(trimmed, m_current);
    m_userPresetsEnabled = true;
    m_currentPresetName = trimmed;

    saveStateToSettings();
    emit presetsListChanged();
    emit themeChanged();
}

void ThemeManager::deleteUserPreset(const QString &name)
{
    if (!m_userPresets.contains(name)) return;
    m_userPresets.remove(name);

    if (m_currentPresetName == name) {
        if (!m_userPresets.isEmpty()) {
            m_currentPresetName = m_userPresets.firstKey();
            m_current = m_userPresets.value(m_currentPresetName);
        } else {
            m_userPresetsEnabled = false;
            m_currentPresetName = m_isDarkMode ? "Dark" : "Light";
            m_current = m_isDarkMode ? builtInDark() : builtInLight();
        }
    }

    saveStateToSettings();
    emit presetsListChanged();
    emit themeChanged();
}

void ThemeManager::setRoleColor(ColorRole role, const QColor &color)
{
    switch (role) {
    case Header:     m_current.header = color; break;
    case StatusBar:  m_current.statusBar = color; break;
    case Navigation: m_current.navigation = color; break;
    case Workspace:  m_current.workspace = color; break;
    case Contour:    m_current.contour = color; break;
    case Background: m_current.background = color; break;
    }
    int luma = qGray(m_current.workspace.rgb());
    m_current.isDarkText = (luma < 128);

    saveStateToSettings();
    emit themeChanged();
}

QColor ThemeManager::roleColor(ColorRole role) const
{
    switch (role) {
    case Header:     return m_current.header;
    case StatusBar:  return m_current.statusBar;
    case Navigation: return m_current.navigation;
    case Workspace:  return m_current.workspace;
    case Contour:    return m_current.contour;
    case Background: return m_current.background;
    }
    return Qt::white;
}

void ThemeManager::loadFromSettings()
{
    QSettings s("MyFileManager", "Appearance");
    m_userPresetsEnabled = s.value("userPresetsEnabled", false).toBool();
    m_isDarkMode = s.value("isDarkMode", false).toBool();
    m_currentPresetName = s.value("currentPresetName", m_isDarkMode ? "Dark" : "Light").toString();

    int count = s.beginReadArray("UserPresets");
    for (int i = 0; i < count; ++i) {
        s.setArrayIndex(i);
        QString name = s.value("name").toString();
        if (name.isEmpty()) continue;
        ThemeConfig cfg;
        cfg.header     = s.value("header", builtInLight().header).value<QColor>();
        cfg.statusBar  = s.value("statusBar", builtInLight().statusBar).value<QColor>();
        cfg.navigation = s.value("navigation", builtInLight().navigation).value<QColor>();
        cfg.workspace  = s.value("workspace", builtInLight().workspace).value<QColor>();
        cfg.contour    = s.value("contour", builtInLight().contour).value<QColor>();
        cfg.background = s.value("background", builtInLight().background).value<QColor>();
        cfg.isDarkText = s.value("isDarkText", false).toBool();
        m_userPresets.insert(name, cfg);
    }
    s.endArray();

    if (m_userPresetsEnabled && m_userPresets.contains(m_currentPresetName)) {
        m_current = m_userPresets.value(m_currentPresetName);
    } else if (!m_userPresetsEnabled) {
        m_current = m_isDarkMode ? builtInDark() : builtInLight();
    } else {
        m_current.header     = s.value("cur_header", m_current.header).value<QColor>();
        m_current.statusBar  = s.value("cur_statusBar", m_current.statusBar).value<QColor>();
        m_current.navigation = s.value("cur_navigation", m_current.navigation).value<QColor>();
        m_current.workspace  = s.value("cur_workspace", m_current.workspace).value<QColor>();
        m_current.contour    = s.value("cur_contour", m_current.contour).value<QColor>();
        m_current.background = s.value("cur_background", m_current.background).value<QColor>();
        m_current.isDarkText = s.value("cur_isDarkText", false).toBool();
    }
}

void ThemeManager::saveStateToSettings()
{
    QSettings s("MyFileManager", "Appearance");
    s.setValue("userPresetsEnabled", m_userPresetsEnabled);
    s.setValue("isDarkMode", m_isDarkMode);
    s.setValue("currentPresetName", m_currentPresetName);

    s.setValue("cur_header", m_current.header);
    s.setValue("cur_statusBar", m_current.statusBar);
    s.setValue("cur_navigation", m_current.navigation);
    s.setValue("cur_workspace", m_current.workspace);
    s.setValue("cur_contour", m_current.contour);
    s.setValue("cur_background", m_current.background);
    s.setValue("cur_isDarkText", m_current.isDarkText);

    s.beginWriteArray("UserPresets");
    int idx = 0;
    for (auto it = m_userPresets.constBegin(); it != m_userPresets.constEnd(); ++it) {
        s.setArrayIndex(idx++);
        s.setValue("name", it.key());
        s.setValue("header", it.value().header);
        s.setValue("statusBar", it.value().statusBar);
        s.setValue("navigation", it.value().navigation);
        s.setValue("workspace", it.value().workspace);
        s.setValue("contour", it.value().contour);
        s.setValue("background", it.value().background);
        s.setValue("isDarkText", it.value().isDarkText);
    }
    s.endArray();
}
