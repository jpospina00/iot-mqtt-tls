// La version que el firmware declara tener, en un solo sitio.
//
// Antes estaba escrita a mano en cuatro archivos, tres de ellos con el
// comentario "debe coincidir con main.cpp": cuatro copias que alguien tenia
// que acordarse de mover a la vez. Y la de main.cpp no llevaba guarda, de modo
// que pisaba la que llega desde la linea de ordenes y dejaba un aviso de
// redefinicion en cada compilacion.
//
// El valor bueno lo define scripts/add_env_defines.py a partir de la variable
// de entorno FIRMWARE_VERSION, que el flujo de trabajo rellena con la etiqueta.
// En una compilacion de escritorio esa variable no existe y vale el respaldo de
// abajo, que dice "local" a proposito: una placa grabada desde el escritorio no
// es ninguna version publicada, y hacerla pasar por una consigue que el aviso
// de esa version la encuentre "ya actualizada" y no instale nada.
#pragma once

#ifndef FIRMWARE_VERSION
  #define FIRMWARE_VERSION "local-sin-etiqueta"
#endif
