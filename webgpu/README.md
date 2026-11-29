# Geração de terrenos com fBM em CPU e GPU usando WebGPU

- A geração do mapa de alturas e a erosão térmica podem ser executadas
  sequencialmente na CPU ou em paralelo com shaders de computação do WebGPU.
- O fBM é construído a partir de ruído de Perlin 2D.
- A erosão no WebGPU alterna entre dois buffers (ping-pong). Cada invocação lê
  seus oito vizinhos da iteração anterior e escreve apenas na própria célula.
- O mapa de alturas final é transferido de volta para a CPU uma única vez;
  a construção da malha permanece na CPU.
- O terreno mantém um tamanho constante de `20x20` unidades no espaço do mundo.
- A interface permite alterar a resolução: `100x100`, `256x256`, `512x512`,
  `1024x1024` ou `2048x2048` células.
- A interface também permite escolher de `2` a `8` oitavas de fBM.
- As opções de iterações de erosão térmica são: `0`, `5`, `10`, `25`, `50` ou `100`.
- Os tempos seguem os mesmos critérios nas duas implementações: fBM, erosão
  (incluindo a transferência final dos dados da GPU para a CPU), construção da
  malha na CPU, soma das etapas de cálculo, geração completa e tempo total até
  a conclusão da primeira renderização.
- Não são utilizadas bibliotecas de renderização ou auxiliares.

## Executar

```powershell
cd webgpu
npm install
npm run build
npm run serve
```

Depois, abra:

```text
http://localhost:8080
```

O WebGPU exige um navegador compatível e um contexto seguro. O endereço
`localhost` é considerado seguro para desenvolvimento local.
