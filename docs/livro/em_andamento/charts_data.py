bars('graf01_fps_play.svg','Quadros por segundo durante o Play','Quanto maior, mais fluido. O monitor de teste mostra no máximo 120 quadros por segundo.',
 [('Vista Game, câmera girando',[16.9,116.0]),('Scene e Game lado a lado',[73.6,116.3])],'fps',1,None,BA)
bars('graf02_pior_quadro.svg','O quadro mais lento em 3600 quadros','Quanto menor, melhor. Um quadro longo aparece como engasgo. Direct3D 12.',
 [('Antes',[101.6]),('Depois',[8.40])],'ms',1,None,None)
bars('graf03_custo_passes.svg','Custo de GPU por passe de iluminação (Direct3D 12)','Quanto menor, melhor. Medianas na RX 6500 XT (8 GB), vista Game em Play.',
 [('Leitura das sondas de GI',[0.30]),('GTAO (8 amostras)',[0.40]),('GTAO (16 amostras)',[0.50]),('Acumulação temporal do RT',[0.60]),('GTAO (32 amostras)',[0.70]),('SSAO',[0.70]),('Ray tracing com sondas',[0.70]),('Luz volumétrica',[0.90]),('Ray tracing com GI por RT',[1.60])],'ms',2,None,None,'Medido em 7 de dezembro de 2026. No Vulkan, o SSAO custou 0,80 ms.')
bars('graf04_fps_luz.svg','Quadros por segundo por combinação de iluminação','Quanto maior, melhor. Médias na RX 6500 XT (8 GB), vista Game em Play.',
 [('Tudo desligado, só GTAO',[367,284]),('Com sondas de GI',[321,254]),('Sondas + luz volumétrica',[253,206]),('RT + sondas + volumétrica',[216,182]),('RT + volumétrica (sem sondas)',[190,161])],'fps',0,None,[('Direct3D 12','#257de0'),('Vulkan','#d97706')],'Medido em 7 de dezembro de 2026. Com ray tracing ligado, as sondas deixam o quadro mais rápido.')
