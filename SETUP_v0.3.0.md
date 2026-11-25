# 🛠️ Guia de Setup — Dependências v0.3.0

Este guia descreve como configurar o ambiente para compilar o Steamify Cam v0.3.0 com suporte a ONNX Runtime + DirectML.

---

## 📋 Requisitos

### **Windows 10/11**
- Visual Studio 2022 (C++20)
- CMake 3.28+
- Git

### **Dependências Essenciais**
- **ONNX Runtime** (C++ API com DirectML)
- **OpenCV** (C++ com core + imgproc)
- **OBS Studio SDK** (já configurado)
- **Qt6** (já configurado)

---

## 🔧 Instalação de Dependências (Windows)

### **1. ONNX Runtime + DirectML**

#### **Opção A: Via vcpkg (Recomendado)**

```bash
# Clonar vcpkg (se não tiver)
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
.\vcpkg\bootstrap-vcpkg.bat

# Instalar ONNX Runtime com suporte DirectML
.\vcpkg install onnxruntime[directml]:x64-windows
```

#### **Opção B: Download Manual**

```bash
# Download do ONNX Runtime pre-built (Windows)
# https://github.com/microsoft/onnxruntime/releases

# Extrair para C:\deps\onnxruntime\
# Estrutura esperada:
# C:\deps\onnxruntime\
# ├── include\
# │   └── onnxruntime\
# │       ├── onnxruntime_cxx_api.h
# │       └── ...
# └── lib\
#     ├── onnxruntime.lib
#     └── onnxruntime.dll
```

### **2. OpenCV**

#### **Opção A: Via vcpkg**

```bash
.\vcpkg install opencv:x64-windows
```

#### **Opção B: Download Manual**

```bash
# Download do OpenCV pre-built
# https://opencv.org/releases/

# Extrair para C:\deps\opencv\
```

---

## 🔗 Configurar CMake com Dependências

### **Criar arquivo CMakeUserPresets.json** (Windows)

No raiz do projeto, criar `CMakeUserPresets.json`:

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "default",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_PREFIX_PATH": "C:/vcpkg/installed/x64-windows;C:/deps/onnxruntime;C:/deps/opencv"
      }
    }
  ]
}
```

Ou passar via CLI:

```bash
cmake -B build \
  -DCMAKE_PREFIX_PATH="C:/vcpkg/installed/x64-windows;C:/deps/onnxruntime;C:/deps/opencv" \
  -DCMAKE_BUILD_TYPE=Release
```

---

## 🏗️ Compilar o Projeto

```bash
# Configure
cmake -B build \
  -DCMAKE_PREFIX_PATH="C:/vcpkg/installed/x64-windows" \
  -G "Visual Studio 17 2022"

# Build
cmake --build build --config Release -j$(nproc)

# Verificar se compilou sem erros
echo "✓ Build concluído!"
```

---

## ⚙️ Verificar Instalação

Criar arquivo de teste `test_onnx_setup.cpp`:

```cpp
#include <iostream>
#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>

int main() {
    // Test ONNX Runtime
    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "test");
    std::cout << "✓ ONNX Runtime versão: " << ORT_VERSION_STRING << std::endl;
    
    // Test OpenCV
    cv::Mat img(100, 100, CV_32F);
    std::cout << "✓ OpenCV funcional" << std::endl;
    
    return 0;
}
```

Compilar:
```bash
cl /std:c++20 test_onnx_setup.cpp \
  /I"C:\vcpkg\installed\x64-windows\include" \
  /I"C:\vcpkg\installed\x64-windows\include\opencv4" \
  /link onnxruntime.lib opencv_core.lib
```

---

## 📦 Troubleshooting

### **Erro: "Could not find ONNX"**
- Verificar se ONNX Runtime está instalado via vcpkg
- Verificar `CMAKE_PREFIX_PATH`

### **Erro: "Could not find OpenCV"**
- Verificar se OpenCV está instalado via vcpkg
- Adicionar `-DOpenCV_DIR=C:/vcpkg/installed/x64-windows/lib/cmake/opencv4` ao cmake

### **Erro: "DirectML not found"**
- DirectML vem com Windows 10/11
- Certifique-se de usar `onnxruntime[directml]` (não `onnxruntime[tensorrt]`)

### **Linking errors com ONNX Runtime**
- Garantir que `onnxruntime.dll` está no PATH
- Adicionar ao CMakeLists.txt:
  ```cmake
  target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE ${ONNX_LIB_DIR})
  ```

---

## 🧪 Teste Rápido

Adicionar ao `plugin-main.cpp`:

```cpp
#include "ai/ai-initializer.hpp"

// No export_begin_obs_module():
auto &aiInit = SteamifyCam::AiInitializer::instance();
if (aiInit.initialize()) {
    blog(LOG_INFO, "[Steamify Cam] IA inicializada com sucesso");
    blog(LOG_INFO, "%s", aiInit.getDiagnosticReport().toStdString().c_str());
} else {
    blog(LOG_ERROR, "[Steamify Cam] Erro na IA: %s", aiInit.getInitializationError().toStdString().c_str());
}
```

---

## 📚 Referências

- [ONNX Runtime C++ API Docs](https://onnxruntime.ai/docs/api/cpp/)
- [DirectML Documentation](https://github.com/microsoft/DirectML)
- [OpenCV Installation Guide](https://docs.opencv.org/master/d3/d52/tutorial_windows_install.html)
- [vcpkg Getting Started](https://github.com/Microsoft/vcpkg#getting-started)

---

**Data:** 2026-11-25  
**Status:** ✓ Pronto para começar build
