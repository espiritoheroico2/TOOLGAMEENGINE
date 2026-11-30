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
| 10k Mixed (500 active) | 10000 (500) | 2.20 | 2.14 | 2.82 | 3.57 | 4.01 | 3.63% | 0.03 | 0.08 | 0.19 | 0.43 | 1.42 | 0.04 | 500 | 2000 | 7.0 |
| 100k Mixed (2k active) | 100000 (2000) | 4.93 | 4.75 | 5.99 | 7.15 | 7.22 | 3.29% | 0.13 | 0.39 | 0.39 | 0.56 | 2.93 | 0.41 | 2000 | 8000 | 53.8 |
| 500k Mixed (5k active) | 500000 (5000) | 9.43 | 9.27 | 10.85 | 11.76 | 11.97 | 9.78% | 0.22 | 0.85 | 0.90 | 1.13 | 5.62 | 0.58 | 5000 | 20000 | 251.1 |
| 1M Mixed (5k active) | 1000000 (5000) | 10.27 | 9.82 | 15.04 | 16.61 | 16.81 | 28.45% | 0.24 | 0.83 | 0.90 | 1.26 | 6.27 | 0.61 | 5000 | 20000 | 459.0 |
| Stacks 40x10 (400 dyn) | 401 (400) | 1.77 | 1.75 | 2.57 | 3.31 | 3.64 | 32.27% | 0.02 | 0.08 | 0.16 | 0.39 | 1.09 | 0.03 | 397 | 515 | 2.2 |
| Dense Crowd (1.5k spheres) | 1501 (1500) | 2.75 | 3.03 | 4.20 | 4.57 | 4.91 | 59.35% | 0.12 | 0.30 | 0.28 | 0.25 | 1.38 | 0.33 | 2477 | 1067 | 5.4 |
