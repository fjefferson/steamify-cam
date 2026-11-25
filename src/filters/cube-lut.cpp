#include "cube-lut.hpp"
#include "../presets/cam-presets.hpp"
#include <obs-module.h>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace SteamifyCam {

QString steamifyCamLutsDir() {
    QString dir = QDir(steamifyCamConfigDir()).filePath("luts");
    QDir().mkpath(dir);
    return dir;
}

static uint8_t floatToByte(float v) {
    float clamped = std::max(0.0f, std::min(1.0f, v));
    return static_cast<uint8_t>(std::lround(clamped * 255.0f));
}

bool parseCubeLutFile(const QString &filePath, CubeLutData &outData, QString *errMsg) {
    outData = CubeLutData{};

    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (errMsg) *errMsg = QString("Não foi possível abrir o arquivo LUT: %1").arg(filePath);
        return false;
    }

    int lutSize = 0;
    float domMin[3] = {0.0f, 0.0f, 0.0f};
    float domMax[3] = {1.0f, 1.0f, 1.0f};
    std::vector<float> rgbValues;

    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;

        int hashIdx = line.indexOf('#');
        if (hashIdx != -1) {
            line = line.left(hashIdx).trimmed();
            if (line.isEmpty()) continue;
        }

        const QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.isEmpty()) continue;

        const QString &head = parts[0];
        if (head.compare("TITLE", Qt::CaseInsensitive) == 0) {
            continue;
        }
        if (head.compare("LUT_1D_SIZE", Qt::CaseInsensitive) == 0) {
            if (errMsg) *errMsg = "Apenas LUTs 3D (.cube com LUT_3D_SIZE) são suportadas.";
            return false;
        }
        if (head.compare("LUT_3D_SIZE", Qt::CaseInsensitive) == 0 && parts.size() >= 2) {
            bool ok = false;
            lutSize = parts[1].toInt(&ok);
            if (!ok || lutSize < 2 || lutSize > 128) {
                if (errMsg) *errMsg = QString("Tamanho de LUT inválido: %1").arg(parts[1]);
                return false;
            }
            rgbValues.reserve(static_cast<size_t>(lutSize) * lutSize * lutSize * 3);
            continue;
        }
        if (head.compare("DOMAIN_MIN", Qt::CaseInsensitive) == 0 && parts.size() >= 4) {
            domMin[0] = parts[1].toFloat();
            domMin[1] = parts[2].toFloat();
            domMin[2] = parts[3].toFloat();
            continue;
        }
        if (head.compare("DOMAIN_MAX", Qt::CaseInsensitive) == 0 && parts.size() >= 4) {
            domMax[0] = parts[1].toFloat();
            domMax[1] = parts[2].toFloat();
            domMax[2] = parts[3].toFloat();
            continue;
        }

        if (parts.size() >= 3) {
            bool okR = false, okG = false, okB = false;
            float r = parts[0].toFloat(&okR);
            float g = parts[1].toFloat(&okG);
            float b = parts[2].toFloat(&okB);
            if (okR && okG && okB) {
                float spanR = domMax[0] - domMin[0];
                float spanG = domMax[1] - domMin[1];
                float spanB = domMax[2] - domMin[2];
                if (spanR > 1e-6f) r = (r - domMin[0]) / spanR;
                if (spanG > 1e-6f) g = (g - domMin[1]) / spanG;
                if (spanB > 1e-6f) b = (b - domMin[2]) / spanB;
                rgbValues.push_back(r);
                rgbValues.push_back(g);
                rgbValues.push_back(b);
            }
        }
    }

    if (lutSize < 2) {
        if (errMsg) *errMsg = "Cabeçalho LUT_3D_SIZE não encontrado no arquivo .cube.";
        return false;
    }

    const size_t expectedEntries = static_cast<size_t>(lutSize) * lutSize * lutSize;
    if (rgbValues.size() < expectedEntries * 3) {
        if (errMsg) {
            *errMsg = QString("Arquivo .cube incompleto (%1 de %2 entradas).")
                          .arg(rgbValues.size() / 3)
                          .arg(expectedEntries);
        }
        return false;
    }

    // Mapeia 3D (R mais rápido, depois G, depois B) para textura 2D strip: largura = N*N, altura = N
    // x = b * N + r, y = g
    const int width = lutSize * lutSize;
    const int height = lutSize;
    outData.size = lutSize;
    outData.rgbaPixels.resize(static_cast<size_t>(width) * height * 4);

    for (int b = 0; b < lutSize; ++b) {
        for (int g = 0; g < lutSize; ++g) {
            for (int r = 0; r < lutSize; ++r) {
                const size_t srcIdx = (static_cast<size_t>(b) * lutSize * lutSize +
                                       static_cast<size_t>(g) * lutSize +
                                       static_cast<size_t>(r)) * 3;
                const int x = b * lutSize + r;
                const int y = g;
                const size_t dstIdx = (static_cast<size_t>(y) * width + static_cast<size_t>(x)) * 4;

                outData.rgbaPixels[dstIdx + 0] = floatToByte(rgbValues[srcIdx + 0]);
                outData.rgbaPixels[dstIdx + 1] = floatToByte(rgbValues[srcIdx + 1]);
                outData.rgbaPixels[dstIdx + 2] = floatToByte(rgbValues[srcIdx + 2]);
                outData.rgbaPixels[dstIdx + 3] = 255;
            }
        }
    }

    return true;
}

QList<CubeLutEntry> listAvailableCubeLuts() {
    QList<CubeLutEntry> result;

    auto appendFromDir = [&result](const QString &dirPath, bool builtIn) {
        if (dirPath.isEmpty()) return;
        QDir baseDir(dirPath);
        if (!baseDir.exists()) return;

        QList<CubeLutEntry> localList;
        QDirIterator it(dirPath, QStringList() << "*.cube" << "*.CUBE", QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            QFileInfo fi = it.fileInfo();
            if (fi.fileName().startsWith("._")) continue;

            QString relDir = baseDir.relativeFilePath(fi.absolutePath());
            QString baseName = fi.completeBaseName().replace('_', ' ');
            CubeLutEntry entry;
            if (!relDir.isEmpty() && relDir != ".") {
                entry.name = QString("%1 / %2").arg(relDir.replace('\\', '/'), baseName);
            } else {
                entry.name = baseName;
            }
            entry.filePath = fi.absoluteFilePath();
            entry.isBuiltIn = builtIn;
            localList.append(entry);
        }

        std::sort(localList.begin(), localList.end(), [](const CubeLutEntry &a, const CubeLutEntry &b) {
            return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
        });
        result.append(localList);
    };

    char *moduleLutsPath = obs_module_file("luts");
    if (moduleLutsPath) {
        appendFromDir(QString::fromUtf8(moduleLutsPath), true);
        bfree(moduleLutsPath);
    }

    appendFromDir(steamifyCamLutsDir(), false);
    return result;
}

bool importCubeLutFile(const QString &sourcePath, QString &outDestPath, QString &errMsg) {
    CubeLutData test;
    if (!parseCubeLutFile(sourcePath, test, &errMsg)) {
        return false;
    }

    QFileInfo srcInfo(sourcePath);
    QString fileName = srcInfo.fileName();
    if (!fileName.endsWith(".cube", Qt::CaseInsensitive)) {
        fileName += ".cube";
    }

    QString destPath = QDir(steamifyCamLutsDir()).filePath(fileName);
    if (QFileInfo(destPath).absoluteFilePath() != srcInfo.absoluteFilePath()) {
        if (QFile::exists(destPath)) {
            QFile::remove(destPath);
        }
        if (!QFile::copy(sourcePath, destPath)) {
            errMsg = QString("Não foi possível copiar a LUT para: %1").arg(destPath);
            return false;
        }
    }

    outDestPath = destPath;
    return true;
}

} // namespace SteamifyCam
