#pragma once

#include <QString>
#include <QList>
#include <cstdint>
#include <vector>

namespace SteamifyCam {

struct CubeLutEntry {
    QString name;
    QString filePath;
    bool isBuiltIn = false;
};

struct CubeLutData {
    int size = 0; // N (ex: 17, 33, 65) -> textura 2D (N*N) x N RGBA8
    std::vector<uint8_t> rgbaPixels;

    bool isValid() const {
        return size >= 2 && rgbaPixels.size() == static_cast<size_t>(size * size * size * 4);
    }
};

QString steamifyCamLutsDir();
bool parseCubeLutFile(const QString &filePath, CubeLutData &outData, QString *errMsg = nullptr);
QList<CubeLutEntry> listAvailableCubeLuts();
bool importCubeLutFile(const QString &sourcePath, QString &outDestPath, QString &errMsg);

} // namespace SteamifyCam
