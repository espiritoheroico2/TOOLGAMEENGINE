# Relatório de Telemetria da Física Newtoon (WS-01 / Benchmark)

## 1. Auditoria de Tamanho das Estruturas (`sizeof`)

| Estrutura | Tamanho (Bytes) | Alinhamento | 1 Milhão de Corpos (MiB) |
| :--- | ---: | ---: | ---: |
| `Vec3` | 12 | 4 | 11.44 |
| `Quat` | 16 | 4 | 15.26 |
| `Mat3` | 36 | 4 | 34.33 |
| `AABB` | 24 | 4 | 22.89 |
| `Transform` | 40 | 4 | 38.15 |
| `Rigidbody` | 120 | 4 | 114.44 |
| `Collider` | 88 | 8 | 83.92 |
| `BVH4Node` | 112 | 16 | 106.81 |
| `Transform + Rigidbody + Collider` | 248 | 16 | 236.51 |

## 2. Resultados por Cenário (Aquecimento + 3 Execuções Consecutivas)

| Cenário | Corpos (Ativos) | Mean (ms) | p50 (ms) | p95 (ms) | p99 (ms) | Pior (ms) | Variação 3x | Integrate | Prepare | Broad | Narrow | Solver | Finish | Pares | Contatos | Memória (MiB) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10k Mixed (500 active) | 10000 (500) | 2.52 | 2.27 | 4.05 | 6.05 | 6.34 | 10.35% | 0.03 | 0.07 | 0.20 | 0.45 | 1.72 | 0.04 | 500 | 2000 | 7.3 |
| 100k Mixed (2k active) | 100000 (2000) | 5.27 | 5.01 | 6.89 | 7.99 | 8.95 | 6.61% | 0.15 | 0.33 | 0.38 | 0.44 | 3.39 | 0.43 | 2000 | 8000 | 56.5 |
| 500k Mixed (5k active) | 500000 (5000) | 7.89 | 7.72 | 9.23 | 9.45 | 9.49 | 9.14% | 0.21 | 0.56 | 0.63 | 0.93 | 4.90 | 0.50 | 5000 | 20000 | 264.8 |
| 1M Mixed (5k active) | 1000000 (5000) | 9.24 | 8.31 | 15.08 | 16.33 | 16.50 | 25.68% | 0.23 | 0.58 | 0.63 | 1.08 | 5.94 | 0.59 | 5000 | 20000 | 483.8 |
| Stacks 40x10 (400 dyn) | 401 (400) | 2.18 | 2.08 | 3.56 | 4.05 | 6.56 | 28.71% | 0.02 | 0.08 | 0.17 | 0.44 | 1.43 | 0.03 | 395 | 661 | 2.2 |
| Dense Crowd (1.5k spheres) | 1501 (1500) | 3.51 | 3.55 | 6.12 | 6.43 | 6.75 | 82.42% | 0.14 | 0.35 | 0.32 | 0.35 | 1.85 | 0.38 | 2490 | 1067 | 5.4 |
