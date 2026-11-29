# Geração de terrenos com fBM em CPU e GPU usando OpenGL

- A geração do mapa de alturas e a erosão térmica podem ser executadas
  sequencialmente na CPU ou em paralelo com shaders de computação do OpenGL.
- O fBM é construído a partir de ruído de Perlin 2D.
- A erosão na GPU alterna entre dois buffers (ping-pong). Cada invocação lê
  seus oito vizinhos da iteração anterior e escreve apenas na própria célula.
- O mapa de alturas final é transferido de volta para a CPU uma única vez;
  a construção da malha permanece na CPU.
- O terreno mantém um tamanho constante de `20x20` unidades no espaço do mundo.
- A interface permite alterar a resolução: `100x100`, `256x256`, `512x512`,
  `1024x1024` ou `2048x2048` células.
- A interface também permite escolher de `2` a `8` oitavas de fBM.
- As opções de iterações de erosão térmica são: `0`, `5`, `10`, `25`, `50` ou `100`.
- São exibidos os tempos de fBM, erosão, construção da malha, soma das etapas
  de cálculo e geração completa.
- A aplicação é escrita em C++ e utiliza GLFW e GLAD, instalados pelo vcpkg.

## Executar

É necessário ter Windows, Visual Studio 2022 ou Build Tools com suporte a C++,
Windows SDK, CMake 3.25 ou superior, vcpkg e uma GPU compatível com OpenGL 4.5.

No Developer PowerShell do Visual Studio 2022, ajuste `VCPKG_ROOT` para o local
onde o vcpkg está instalado e execute:

```powershell
cd opengl
$env:VCPKG_ROOT = "C:\dev\vcpkg"
.\build.ps1 -Configuration Release
.\build\Release\terrain_opengl.exe
```

Na interface, escolha o modo de geração e os parâmetros e clique em **Generate**.
Arraste com o botão esquerdo do mouse para girar a câmera, use a roda para
aproximar ou afastar e pressione `Esc` para sair.
