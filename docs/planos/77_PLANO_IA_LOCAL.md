# 77 - Ferramentas de IA que rodam localmente na ToolEngine

Data: 2026-12-10. Regra do usuario: toda ferramenta de IA precisa, no fim, rodar **localmente** na engine.
O Google Colab (GPU G4) serve so para **treinar ou preparar** modelos; o resultado (pesos) vem para o repositorio
e roda na maquina do usuario (RX 6500 XT 8 GB, sem nucleos de matriz, 144 GB/s de memoria).

## 1. Denoiser neural do RT (Q-199) - experimento com portao de corte

**Situacao atual.** O RT ja tem um denoiser bilateral matematico (profundidade + normal, `rt_lightprism.hlsl`,
`rtDenoise`, forca 0.85) e acumulacao temporal (`rt_accum.hlsl`).

**Risco de custo.** Numa GPU sem nucleos de matriz e com 144 GB/s, uma U-Net em 1080p custa varios ms. Isso e mais
que o proprio passe de RT (DXR `rt_screen` 1.8 ms). Por isso a rede so entra numa forma pequena:
- **predicao de kernel**: a rede preve os pesos do filtro que ja existe, em vez de pintar a imagem;
- **resolucao do RT** (meia resolucao), so no sinal de GI/AO, que e de baixa frequencia;
- **HLSL compute puro**: pesos em buffer, sem dependencia nova.

**Resultado do passo 2 (roofline, `tools/denoise/roofline.md`).** A 1080p inteiro o portao de 1,0 ms e inalcancavel (KPN 3-4 convs de 16-24 canais: 12-22 ms em FP16; U-Net pequeno: 10-36 ms). So fecha com uma KPN minuscula (3 convs 3x3 de 8 canais, ~3,2k MAC/px) na resolucao do RT (960x540), em FP16 fundida em um dispatch: ~0,96 ms estimado a 30% de eficiencia (1,4 ms a 20%). Limite e compute, nao memoria. Passo 1: comando `rt.dump` implementado (formato float32 HWC + meta.json), medida de PSNR pendente (editor nao pode ser rodado: ver doc 62, Q-199).

**Portao (mede antes de seguir).** So entra no produto se as tres condicoes valerem; se nao, o experimento fica
documentado e para:
- qualidade melhor que o bilateral contra uma referencia acumulada (PSNR ou SSIM maior na mesma cena e camera);
- custo <= 1.0 ms em 1080p na RX 6500 XT;
- sem fantasmas visiveis em movimento (orbit do `perf.bench`).

**Passos.**
1. Dados (local). O comando de console grava pares: entrada ruidosa de 1 quadro (GI/AO, normal, profundidade,
   albedo) e referencia de muitos quadros acumulados com a camera parada. Varias cameras do Bistro e do `test ecs`.
2. Estimativa de custo (roofline) da rede candidata na 6500 XT antes de treinar.
3. Treino no Colab (PyTorch), rede minuscula; exporta os pesos em arquivo binario simples.
4. Inferencia em HLSL compute na engine, opcional em Settings (`rtDenoise` ganha o modo "neural").
5. Medicao contra o portao; registro no doc 76 secao 6.

## 2. LOD automatico na importacao (Q-200) - sem IA

A engine ja tem simplificacao por quadricas (`engine/render/include/tool/render/mesh_simplify.hpp`, Garland-Heckbert,
preserva bordas, quinas e costuras de UV). IA nao ganha do QEM nesse problema de forma que valha o custo. Falta:
- gerar a cadeia de LOD (por exemplo 100/50/25/12%) na importacao, guardada no cache de importacao (Q-197);
- trocar o LOD por tamanho na tela, com histerese para nao piscar;
- campos no Inspector (ligar/desligar, porcentagens, distancias).

## 3. Mocap por camera ou video (Q-201, Q-202) - grande, com pre-requisito

**Pre-requisito: a engine nao tem animacao de esqueleto** (nenhum codigo de skinning ou osso). Ordem:
1. **Q-201 Animacao de esqueleto:** importar skins e clipes do glTF/FBX, skinning na GPU, componente Animator,
   tocar e misturar clipes.
2. **Q-202 Mocap local:**
   - entrada: webcam (Media Foundation) ou arquivo de video;
   - pose: modelo pronto e leve de pose 3D (familia MediaPipe/RTMPose, licenca a confirmar), rodando localmente
     (ONNX Runtime com DirectML ou port para HLSL; decidir com medicao);
   - retarget: pontos do corpo -> esqueleto humanoide com IK simples, suavizacao temporal;
   - modos: "ao vivo" (o personagem segue a camera) e "gravar" (vira um clipe salvo no projeto);
   - nao precisa treinar do zero; o Colab so entra se for preciso ajustar o modelo.

## 4. Outras ideias registradas (sem data)

- Texturas PBR a partir de foto (mapas normal/roughness/AO, textura sem emenda).
- Imagem -> modelo 3D em janela propria (modelos abertos; versoes pequenas podem rodar em 8 GB).
- Terreno: erosao hidraulica na GPU + mapas de altura reais ou gerados.
- Autocomplete de codigo: modelo pequeno ajustado (LoRA) no Colab, rodando quantizado localmente.
- Pedestres e trafego: flow field + desvio local (RVO) no ECS; algoritmo classico, sem IA.
