<p align="center">
  <img src="recursos/cutefish-app-store.svg" alt="" width="128">
</p>

# App Store para Cutefish

Una tienda de apps para el escritorio Cutefish. Busca, instala, actualiza y
elimina apps de Flathub y de los repositorios de Debian desde una sola ventana, y
trae las apps hechas para Cutefish.

![La sección Apps Cutefish](docs/apps-cutefish.png)

## Instalar

Necesitas Debian 13 de 64 bits (amd64) con el escritorio Cutefish. Descarga el
`.deb` de la [última versión](https://github.com/RicardoSync/cutefish-app-store/releases/latest)
e instálalo desde la carpeta donde quedó:

```sh
sudo apt install ./cutefish-app-store-0.3.0.deb
```

`apt` trae lo que falte. Aparece en el lanzador como **App Store**. Para quitarla:
`sudo apt remove cutefish-app-store`; las apps que instalaste con ella se quedan.

## Qué hace

| Sección             | Qué hay                                                              |
|---------------------|----------------------------------------------------------------------|
| **Inicio**          | Saludo, fecha, hora y las apps populares y en tendencia de Flathub.  |
| **Categorías**      | Flathub y Debian a la vez, con filtro. También el buscador.          |
| **Apps Cutefish**   | Las del catálogo público y la propia tienda, siempre al día.          |
| **Temas**           | Los temas de Cutefish publicados en GitHub: ponerlos y quitarlos.    |
| **Instaladas**      | Tus apps, para abrirlas o eliminarlas, y **Limpiar** lo que sobra.   |
| **Actualizaciones** | La lista completa, por grupos: una por una o todas a la vez.         |

- Una app que está en Flathub y en Debian sale una sola vez; en su ficha se elige
  desde dónde instalarla.
- **Avance**: en la tarjeta de abajo a la izquierda, en la ficha y en la barra
  superior, donde también se puede cancelar. Al terminar avisa con una notificación.
- **Sin Flatpak**: al instalar la primera app de Flathub ofrece instalarlo y añade Flathub.
- **Archivos**: abre los `.deb` y los `.flatpakref` con doble clic y pregunta antes de instalar.
- **Permisos**: la ficha de cada app de Flathub dice qué puede usar (archivos, cámara, red…).
- **Se actualiza sola**: avisa cuando hay una versión nueva de la tienda, la instala y ofrece reiniciarse.
- **Dock**: menú propio y número de actualizaciones.

El resto de este documento es para quien quiera modificar el programa.

## Compilar

Hacen falta `build-essential`, `cmake`, `ninja-build` y `cutefish-toolkit`.

    cmake -S . -B build -G Ninja
    ninja -C build
    ./build/pruebas              # sin pantalla ni internet; no toca lo instalado
    ./build/cutefish-app-store   # abrirla sin instalar

Para crear el paquete:

    cpack --config build/CPackConfig.cmake

`--seccion cutefish` (o `inicio`, `categorias`, `temas`, `instaladas`, `actualizaciones`)
abre en esa página; si ya está abierta, la reutiliza.

## Apps Cutefish

Salen del catálogo [cutefish-apps](https://github.com/RicardoSync/cutefish-apps): añadir una
no obliga a publicar otra tienda. **Para publicar la tuya, sigue su README.**

Se lee su `index.json`, se baja el `.deb` del release de cada autor, se comprueba su suma
SHA-256 y PackageKit lo instala con sus dependencias. La última copia del catálogo queda en
`~/.cache/cutefish-app-store/apps.json` para cuando no hay internet. Se descartan las fichas
con nombres del sistema o con direcciones que no sean de los releases de su repositorio.

La tienda no va en el catálogo: busca su versión en `releases/latest`, igual que Apolo y
Control Center si el catálogo falla. Su release debe llevar un `.deb` y una etiqueta
`vX.Y.Z` igual a la versión del paquete; si no coinciden, seguiría ofreciendo la actualización.

## Temas

Son los «looks» de [cutefishos/looks](https://github.com/cutefishos/looks). Se lee su
`index.json`, se comprueba la suma SHA-256 de cada `look.json`, se guardan en
`~/.local/share/cutefish/looks` y Cutefish los pone por D-Bus (`setLook`). Los iconos
que traiga un tema solo se admiten si son dibujos SVG sin código ni enlaces externos.

## Debian

- El catálogo es el AppStream que publica Debian. Se guarda en
  `~/.cache/cutefish-app-store/debian` con sus iconos y se renueva cada semana.
- Las apps instaladas de otros repositorios (Chrome, VS Code…) también se listan,
  se actualizan y se eliminan, pero todavía no salen al buscar.
- La contraseña la pide el sistema (polkit); la app nunca la ve.
- Antes de instalar o quitar se simula: no instala nada que obligue a quitar otro
  paquete, enseña lo que se iría al eliminar y se niega a tocar los paquetes del
  escritorio o los imprescindibles.

## Código (MVC)

- `src/dto/`: datos que viajan entre capas
- `src/dao/`: catálogos (`flathub`, `debian` y `catalogos`, que los une), gestores
  (`flatpak`, `debian` y `gestores`), PackageKit, las apps Cutefish (`propias`), temas, imágenes, cuenta, dock y notificaciones
- `src/controller/`: decide; `biblioteca` lleva lo instalado y la cola de trabajos,
  `tienda` une la ventana con todo, `imagenes` descarga iconos y capturas
- `src/view/`: ventana, páginas, componentes y barra superior
- `src/util/`: texto, YAML, recursos y ejecución de programas

Los DAO bloquean: los controladores los llaman siempre desde otro hilo
(`base::ThreadPool`) y la respuesta vuelve al hilo de la interfaz. Los cambios van
en cola, de uno en uno.

## Licencia

GPL-3.0.
