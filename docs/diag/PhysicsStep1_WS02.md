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
| 10k Mixed (500 active) | 10000 (500) | 2.50 | 2.28 | 4.20 | 4.83 | 5.81 | 7.45% | 0.09 | 0.33 | 0.18 | 0.44 | 1.42 | 0.04 | 500 | 2000 | 6.3 |
| 100k Mixed (2k active) | 100000 (2000) | 5.28 | 5.14 | 6.17 | 7.09 | 7.30 | 5.90% | 0.44 | 0.50 | 0.34 | 0.60 | 2.90 | 0.38 | 2000 | 8000 | 53.0 |
| 500k Mixed (5k active) | 500000 (5000) | 10.38 | 10.34 | 11.29 | 12.02 | 12.26 | 4.15% | 1.07 | 1.61 | 0.86 | 1.21 | 4.94 | 0.56 | 5000 | 20000 | 250.0 |
| 1M Mixed (5k active) | 1000000 (5000) | 11.96 | 11.74 | 13.11 | 13.54 | 13.64 | 3.07% | 1.89 | 2.56 | 0.70 | 1.18 | 4.97 | 0.50 | 5000 | 20000 | 457.4 |
| Stacks 40x10 (400 dyn) | 401 (400) | 1.93 | 1.91 | 3.07 | 3.52 | 3.78 | 26.82% | 0.02 | 0.08 | 0.19 | 0.40 | 1.21 | 0.03 | 397 | 515 | 1.5 |
| Dense Crowd (1.5k spheres) | 1501 (1500) | 2.33 | 2.32 | 3.63 | 3.77 | 4.16 | 40.46% | 0.13 | 0.31 | 0.31 | 0.24 | 0.90 | 0.37 | 2485 | 1072 | 4.7 |
