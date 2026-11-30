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
| 10k Mixed (500 active) | 10000 (500) | 1.35 | 1.33 | 1.64 | 1.77 | 1.85 | 13.83% | 0.02 | 0.07 | 0.19 | 0.41 | 0.63 | 0.03 | 500 | 2000 | 6.8 |
| 100k Mixed (2k active) | 100000 (2000) | 3.42 | 3.43 | 3.81 | 4.03 | 4.04 | 5.24% | 0.13 | 0.33 | 0.36 | 0.38 | 1.74 | 0.38 | 2000 | 8000 | 54.6 |
| 500k Mixed (5k active) | 500000 (5000) | 5.69 | 5.64 | 6.11 | 6.34 | 6.41 | 2.05% | 0.17 | 0.51 | 0.45 | 0.55 | 3.42 | 0.44 | 5000 | 20000 | 260.1 |
| 1M Mixed (5k active) | 1000000 (5000) | 6.47 | 6.05 | 8.09 | 8.21 | 8.23 | 25.71% | 0.21 | 0.55 | 0.55 | 0.78 | 3.69 | 0.51 | 5000 | 20000 | 479.1 |
| Stacks 40x10 (400 dyn) | 401 (400) | 0.98 | 0.97 | 1.32 | 1.43 | 1.64 | 3.12% | 0.01 | 0.06 | 0.16 | 0.38 | 0.35 | 0.02 | 490 | 540 | 1.7 |
| Dense Crowd (1.5k spheres) | 1501 (1500) | 2.25 | 2.32 | 2.77 | 2.94 | 3.06 | 5.49% | 0.13 | 0.30 | 0.29 | 0.25 | 0.81 | 0.36 | 2409 | 1366 | 5.4 |
