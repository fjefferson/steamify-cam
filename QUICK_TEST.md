# 🧪 TESTE RÁPIDO v0.3.0-dev (5 minutos)

## 📦 DLL Pronta

```
D:\apps\jeff\plugins-obs\steamify-cam\steamify-cam.dll
```

Tamanho: 247.5 KB | Versão: 0.3.0-dev | Status: ✅ Pronto

---

## ⚡ 3 Passos para Testar

### **1️⃣ Copiar DLL para OBS**

```powershell
# Windows PowerShell
Copy-Item "D:\apps\jeff\plugins-obs\steamify-cam\steamify-cam.dll" `
  "C:\Program Files\obs-studio\obs-plugins\64bit\"
```

**Ou manualmente:**
- Copiar arquivo `steamify-cam.dll`
- Para: `C:\Program Files\obs-studio\obs-plugins\64bit\`

### **2️⃣ Abrir OBS Studio**

```bash
# Executar OBS
"C:\Program Files\obs-studio\bin\64bit\obs.exe"
```

### **3️⃣ Verificar se Plugin Carregou**

1. Abrir: **Ferramentas** → **Logs de Texto**
2. Procurar pela linha:
   ```
   [Steamify Cam] Versão 0.3.0-dev
   ```
3. Se aparecer ✅ → Plugin carregou com sucesso!

---

## 🎨 Testar Filtro

1. **Adicionar Fonte:**
   - Clicar no "+" em **Fontes**
   - Selecionar **Dispositivo de Vídeo** (sua webcam)
   - OK

2. **Adicionar Filtro:**
   - Clicar no "+" em **Filtros**
   - Buscar: **"Steamify Cam"**
   - Selecionar: **"Steamify Cam — Visual & Cor"**
   - OK

3. **Experimentar:**
   - Ajustar controles deslizantes
   - Testar presets (dropdown)
   - Ver mudanças em tempo real
   - Verificar latência do GPU

---

## ✅ Checklist Rápido

- [ ] Plugin aparece em Ferramentas
- [ ] Filtro aparece na lista de filtros
- [ ] Filtro pode ser adicionado à webcam
- [ ] Presets funcionam
- [ ] Parâmetros podem ser ajustados
- [ ] Nenhum erro nos logs

---

## 🐛 Se Algo Não Funcionar

### **Plugin não aparece**
- Verificar pasta: `C:\Program Files\obs-studio\obs-plugins\64bit\`
- Garantir que `steamify-cam.dll` está lá
- Reiniciar OBS Studio

### **Erro nos logs**
- Abrir: Ferramentas → Logs de Texto
- Procurar por erro com `[Steamify Cam]`
- Verificar se todas as dependências estão ok

### **Filtro não funciona**
- Garantir que a webcam está funcionando
- Reiniciar OBS
- Checar logs para erro

---

## 📊 O Que Esperar

✅ **Deve funcionar (v0.2.0):**
- Filtro GPU nativo
- 7 presets prontos
- Interface visual
- Medidor de GPU
- IA Generativa

⏳ **Não funciona ainda (v0.3.0 IA):**
- Segmentação de fundo
- Auto-framing
- Necessita ONNX Runtime (instalar depois)

---

## 📞 Próximo?

Se tudo funcionou:
1. Testar diferentes presets
2. Testar IA Generativa (Vibe Prompt)
3. Ajustar parâmetros de beleza
4. Validar performance

Se encontrou problema:
1. Checar os logs do OBS
2. Validar instalação da DLL
3. Reporte do erro (message + logs)

---

**Build:** 2026-11-25  
**Versão:** 0.3.0-dev  
**Status:** ✅ Pronto para Teste
