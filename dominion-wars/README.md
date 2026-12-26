# RetroPrism para Dominion Wars

Prueba aislada del renderizador y del reemplazo de texturas en Linux x86-64. Incluye el código del adaptador y una cuadrícula de diagnóstico original. Necesita la copia USA 1.01 del usuario. No se incluyen archivos ni recursos originales del juego.

## Uso

Desde esta carpeta podés ejecutar cada variante por separado. Si usás otra ubicación del CD, pasá la ruta del BIN entre comillas como primer argumento.

```bash
./lanzar.sh
./probar-sabre.sh
```

El segundo comando aplica la cuadrícula amarilla de 1024 × 1024. Para volver al aspecto original cerrá con **F12** y usá el primero. Entrá en **New Game → Federation Alliance Missions → Fleet Setup → Sabre → Captain → Monique Bilecki → Launch Fleet**. El juego está en inglés. **F1** alterna el realce local en dibujos con profundidad de la vista 3D. El filtro arranca apagado. El ejecutable escribe en la terminal las activaciones y el promedio de FPS de la misión cada 120 cuadros.

## Texturas propias

1. Ejecutá `DW_INVENTORY=1 ./lanzar.sh 2>inventario.log`. Entrá en la misión y cerrá normalmente. Las líneas TEXTURE enumeran las claves observadas. No se exportan las imágenes.
2. Creá un PNG con el mismo nombre que el archivo de `prueba-sabre/textures` para cambiar la textura identificada en la Sabre. Ponelo en `mods/textures/`. Usá la distribución UV del recurso original. El PNG debe conservar las proporciones, medir al menos lo mismo que el original y no superar 4096 por lado. Usá alfa binario para recortes. El reemplazo afecta a todos los dibujos que compartan la misma textura.
3. Volvé a abrir `./lanzar.sh`. Las líneas REPLACED confirman la sustitución. Si el PNG es inválido, la línea IGNORED avisa que se conservó el original. Quitá el PNG de la carpeta para desactivar el cambio en la siguiente ejecución.

La clave es `anchoXalto-SHA256.png`, con la x minúscula y dimensiones originales. El hash se calcula sobre los bytes RGBA8 de arriba abajo, ya convertidos desde RGB555/565 y con la clave transparente aplicada. Se excluyen la pantalla de menú y la capa de glifos. Para otros paquetes se admite `DW_MODS=/ruta/al/paquete` con el subdirectorio `textures`. Evitá paquetes de fuentes desconocidas.

## Entorno y alcance

La primera ejecución prepara una copia privada sin modificar el CD. En otra instalación requiere Python 3, unshield, Bash, CMake 3.22+, GCC con i386, G++17, binutils, cabeceras X11, glibc y bibliotecas de 32 bits de libc, libm, libgcc y libX11. En 64 bits necesita SDL2, OpenGL, libpng y OpenSSL con cabeceras de desarrollo. Para audio Bink usa FFmpeg. Se probó con Linux Mint 22.3, SSE2 y una GTX 1070. La salida se fijó en 1920 × 1080 sin bordes. El modo `DW_GL33=1` limita la ruta a OpenGL 3.3. `DW_VOLUME=0` silencia el sonido.

RetroPrism no usa ARM Engine, Wine ni Proton. La lógica sigue siendo x86 de la edición indicada. La versión CPU de emergencia carece de modificaciones. En esta prueba no están el panel F2/F3 de Nova Low, los modelos externos, los videos, el guardado ni la red. La versión previa con telemetría se conserva separada. No se comprobó la campaña completa.
