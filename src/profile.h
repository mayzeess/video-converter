#pragma once

#include <QStringList>

enum class Profile { Reference, Clear };

struct ProfileSpec {
    int width;
    int height;
    int fps;
    int videoKbps;
    QString resolution() const;
};

ProfileSpec profileSpec(Profile profile);
QStringList encodingArguments(Profile profile, const QString &input, const QString &output);
