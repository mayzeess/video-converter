#include "window.h"
#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QPalette>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <dwmapi.h>
#endif

namespace {
void applyAppearance(QApplication &app)
{
    app.setStyle(QStringLiteral("Fusion"));
    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, QColor("#10121d"));
    palette.setColor(QPalette::WindowText, QColor("#e9edf8"));
    palette.setColor(QPalette::Base, QColor("#131725"));
    palette.setColor(QPalette::AlternateBase, QColor("#191e30"));
    palette.setColor(QPalette::Text, QColor("#e9edf8"));
    palette.setColor(QPalette::Button, QColor("#24293e"));
    palette.setColor(QPalette::ButtonText, QColor("#e9edf8"));
    palette.setColor(QPalette::Highlight, QColor("#514d88"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, QColor("#272c43"));
    palette.setColor(QPalette::ToolTipText, QColor("#f0f3ff"));
    palette.setColor(QPalette::Link, QColor("#92d9ff"));
    palette.setColor(QPalette::PlaceholderText, QColor("#a6adc5"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#8991aa"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8991aa"));
    app.setPalette(palette);
    app.setWindowIcon(QIcon(QStringLiteral(":/app/icon-256.png")));

    QFile theme(QStringLiteral(":/app/dark.qss"));
    if (theme.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(theme.readAll()));
}
}

int main(int argc, char **argv)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QApplication app(argc, argv);
    QApplication::setOrganizationName("Nokia206Tools");
    QApplication::setApplicationName("Nokia206Converter");
    QApplication::setApplicationDisplayName(QStringLiteral("Видео для Nokia 206"));
    applyAppearance(app);
    Window window;
#ifdef Q_OS_WIN
    // DWMWA_USE_IMMERSIVE_DARK_MODE is absent from older MinGW SDK headers.
    const BOOL darkCaption = TRUE;
    DwmSetWindowAttribute(reinterpret_cast<HWND>(window.winId()), 20, &darkCaption, sizeof(darkCaption));
#endif
    window.show();
    return app.exec();
}
