# Relatório de Telemetria da Física Newtoon (WS-01 / Benchmark)

## 1. Auditoria de Tamanho das Estruturas (`sizeof`)

| Estrutura | Tamanho (Bytes) | Alinhamento | 1 Milhão de Corpos (MiB) |
| :--- | ---: | ---: | ---: |
| `Vec3` | 16 | 16 | 15.26 |
| `Quat` | 16 | 16 | 15.26 |
| `Mat3` | 48 | 16 | 45.78 |
| `AABB` | 32 | 16 | 30.52 |
| `Transform` | 48 | 16 | 45.78 |
| `Rigidbody` | 192 | 64 | 183.11 |
| `Collider` | 112 | 16 | 106.81 |
| `BVH4Node` | 112 | 16 | 106.81 |
| `Transform + Rigidbody + Collider` | 352 | 16 | 335.69 |

## 2. Resultados por Cenário (Aquecimento + 3 Execuções Consecutivas)

| Cenário | Corpos (Ativos) | Mean (ms) | p50 (ms) | p95 (ms) | p99 (ms) | Pior (ms) | Variação 3x | Integrate | Prepare | Broad | Narrow | Solver | Finish | Pares | Contatos | Memória (MiB) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 10k Mixed (500 active) | 10000 (500) | 3.07 | 3.03 | 3.90 | 4.22 | 4.90 | 10.67% | 0.10 | 0.19 | 0.16 | 0.45 | 2.12 | 0.05 | 500 | 2000 | 10.7 |
| 100k Mixed (2k active) | 100000 (2000) | 8.52 | 7.97 | 11.60 | 12.93 | 13.20 | 18.26% | 1.54 | 0.47 | 0.39 | 0.84 | 4.68 | 0.48 | 2000 | 8000 | 92.2 |
| 500k Mixed (5k active) | 500000 (5000) | 20.25 | 20.28 | 22.51 | 23.57 | 23.86 | 6.10% | 7.49 | 1.77 | 0.72 | 1.48 | 8.00 | 0.63 | 5000 | 20000 | 452.4 |
| 1M Mixed (5k active) | 1000000 (5000) | 29.23 | 29.70 | 31.30 | 33.17 | 33.91 | 6.51% | 14.27 | 2.76 | 0.71 | 1.51 | 9.08 | 0.68 | 5000 | 20000 | 861.0 |
| Stacks 40x10 (400 dyn) | 401 (400) | 2.51 | 2.30 | 4.48 | 5.41 | 6.11 | 31.78% | 0.01 | 0.06 | 0.19 | 0.46 | 1.74 | 0.04 | 373 | 283 | 1.6 |
| Dense Crowd (1.5k spheres) | 1501 (1500) | 3.24 | 2.88 | 5.51 | 5.75 | 6.42 | 47.60% | 0.14 | 0.21 | 0.24 | 0.46 | 1.58 | 0.49 | 2487 | 1082 | 7.9 |
