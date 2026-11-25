# 🧪 Teste da DLL v0.3.0-dev

**Data de Build:** 2026-11-25 13:54:39  
**Versão:** 0.3.0-dev  
**Status:** ✅ BUILD COM SUCESSO

---

## 📦 Localização da DLL

```
D:\apps\jeff\plugins-obs\steamify-cam\build\Release\steamify-cam.dll
```

**Características do Build:**
- Tamanho: 247.5 KB
- Sem erros de compilação
- Sem warnings críticos
- Vinculada a todas as dependências

---

## 🧪 Teste Rápido no OBS Studio

### **Passo 1: Copiar DLL para OBS**

```powershell
# Copiar para plugins do OBS
$obsPlugins = "C:\Program Files\obs-studio\obs-plugins\64bit"
Copy-Item "D:\apps\jeff\plugins-obs\steamify-cam\build\Release\steamify-cam.dll" $obsPlugins\
```

Ou colocar em:
- Windows: `%APPDATA%\obs-studio\plugins\64bit\steamify-cam.dll`

### **Passo 2: Iniciar OBS Studio**

```bash
# Abrir OBS normalmente
"C:\Program Files\obs-studio\bin\64bit\obs.exe"
```

### **Passo 3: Verificar se Plugin Carregou**

1. Menu: **Ferramentas → Logs de Texto**
2. Procurar por:
   ```
   [Steamify Cam] Plugin inicializado
   [Steamify Cam] Versão 0.3.0-dev
   ```

3. Se aparecer ✅ → Plugin carregou com sucesso!

### **Passo 4: Testar Filtro na Webcam**

1. Adicionar uma **fonte de vídeo** (webcam)
2. Clicar no filtro **"+"** → **Filtro**
3. Buscar **"Steamify Cam"** ou **"Steamify Cam — Visual & Cor"**
4. Adicionar filtro
5. Experimentar com presets e parâmetros

---

## ✅ Checklist de Testes

### **Funcionalidades v0.2.0** (esperadas funcionarem)

- [ ] Plugin aparece em Ferramentas → Estúdio Steamify Cam
- [ ] Filtro "Steamify Cam — Visual & Cor" está disponível
- [ ] Presets carregam sem erro
- [ ] Editor de presets abre com interface Qt6
- [ ] Parâmetros podem ser ajustados:
  - [ ] Suavização de pele
  - [ ] Glow
  - [ ] Temperatura
  - [ ] Matiz
  - [ ] Brilho
  - [ ] Contraste
  - [ ] Saturação
  - [ ] Split-toning (sombras/luzes)
  - [ ] Vinheta
- [ ] Presets pré-construídos funcionam:
  - [ ] Natural Glow
  - [ ] Golden Hour
  - [ ] Cinema Teal & Orange
  - [ ] Cyber Neon
  - [ ] P&B Dramático
  - [ ] Retro Filme 90s
  - [ ] Terror / Sombrio
- [ ] IA Generativa (Vibe Prompt):
  - [ ] Dialog de IA acessível
  - [ ] Conexão com Gemini/Groq/OpenAI/Ollama funciona
  - [ ] Geração de filtros por texto funciona
- [ ] Medidor de GPU mostra latência correta

### **Funcionalidades v0.3.0** (ainda não ativas)

- ⏳ Segmentação de fundo (requer ONNX Runtime)
- ⏳ Auto-framing (requer ONNX Runtime)
- ⏳ Detecção de rosto (requer ONNX Runtime)

---

## 🐛 Troubleshooting

### **Plugin não aparece no OBS**

**Problema:** "O plugin não aparece em Ferramentas"

**Solução:**
1. Verificar se DLL está no diretório correto
2. Verificar logs do OBS: Ferramentas → Logs de Texto
3. Procurar por erro de carregamento
4. Reiniciar OBS após colocar a DLL

### **Erro: "Failed to load plugin"**

**Problema:** OBS mostra erro ao carregar plugin

**Solução:**
1. Verificar se todas as dependências estão disponíveis
   - Qt6
   - libobs
   - Windows SDK
2. Usar **Dependency Walker** para verificar DLLs faltantes:
   ```bash
   depends.exe "build\Release\steamify-cam.dll"
   ```

### **Filtro não aparece**

**Problema:** Plugin carrega mas filtro não aparece

**Solução:**
1. Verificar se filtro está registrado em `plugin-main.cpp`
2. Reiniciar OBS
3. Verificar logs para erro de registro

---

## 📊 Performance Esperada

| Métrica | Alvo | Status |
|---------|------|--------|
| Latência do Filtro | <10ms @ 1080p 60fps | ✅ Esperado |
| Uso de CPU | <20% | ✅ Esperado |
| Uso de GPU | <15% | ✅ Esperado |
| Tamanho da DLL | <500KB | ✅ 247 KB |

---

## 📝 O Que Esperar

### **v0.2.0 Funcionalidades** ✅
Tudo deve funcionar como antes:
- Filtro GPU nativo 100% empilhável
- 7 presets prontos
- Interface Qt6 visual
- Medidor de GPU
- IA Generativa para criar filtros

### **v0.3.0 Preparação** 📦
Código está pronto, aguardando:
- Download e instalação de **ONNX Runtime** via vcpkg
- Download e instalação de **OpenCV** via vcpkg
- Descomentário das fontes ONNX no CMakeLists.txt

### **Próximos Passos** 🚀
Após instalar as dependências:
```bash
# 1. Instalar via vcpkg
vcpkg install onnxruntime[directml]:x64-windows opencv:x64-windows

# 2. Descomenta ONNX/OpenCV no CMakeLists.txt
# 3. Recompilar
cmake --build build --config Release

# 4. Novo build incluirá:
# - Segmentação de fundo (RobustVideoMatting)
# - Auto-framing inteligente (YOLOv8-Face)
```

---

## 🎓 Notas Técnicas

### **Build Information**
- **Configuração:** Release (otimizado)
- **Target:** Windows x64
- **Compiler:** MSVC 2026 (CL)
- **C++ Standard:** C++20

### **Commits Nesta Build**
```
2fee0e1 - build: comment ONNX/OpenCV dependencies for now
2d0bc68 - feat(onnx): add ONNX Runtime + DirectML infrastructure
fd60321 - docs: add v0.3.0 phase 1 completion and setup documentation
```

---

## 📞 Próximas Ações

1. **Instalar ONNX Runtime + OpenCV** (opcional, para features v0.3.0):
   ```bash
   vcpkg install onnxruntime[directml]:x64-windows opencv:x64-windows
   ```

2. **Habilitar ONNX no CMakeLists.txt** e recompilar

3. **Testar features de IA** (segmentação, auto-framing)

---

**Data:** 2026-11-25  
**Status:** ✅ Pronto para Teste  
**Responsável:** Steamify Team
