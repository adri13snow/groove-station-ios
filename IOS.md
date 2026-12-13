# GrooveStation en iOS

El motor de audio, los efectos y toda la interfaz QML se reutilizan tal cual.
Lo que cambia para iOS:

- `src/audio/audiooutput_ios.mm`: salida de audio con CoreAudio (RemoteIO) en lugar de Oboe.
  Maneja interrupciones (llamadas, Siri) y cambios de salida (auriculares, Bluetooth).
- `src/platform/ios_support.*`: pantalla siempre encendida.
- `ios/Info.plist.in`: horizontal, pantalla completa, carpeta de sonidos visible en la app Archivos.
- `CMakeLists.txt`: bloque `if(IOS)`.
- Los sonidos propios van en Archivos > GrooveStation > sounds.

## Sin Mac: compilar en la nube (GitHub Actions)

1. Sube el proyecto a un repositorio de GitHub (necesitas incluir `samples/`, `cmake/oboe.cmake` y `third_party/` si los tienes).
2. Pestaña **Actions** > **iOS build** > **Run workflow**.
3. Descarga `GrooveStation-unsigned-ipa`.

El .ipa sale SIN firmar: no se instala tal cual en un iPhone.

## Firmar e instalar en tu iPhone

Hace falta una cuenta Apple Developer (99 USD/año). Con ella:
- Creas un certificado de distribución/desarrollo y un perfil de aprovisionamiento en developer.apple.com
  (la petición de certificado CSR se puede generar con OpenSSL en Windows).
- Cambias `APP_IOS_BUNDLE_ID` (variable `IOS_BUNDLE_ID` del repositorio) por tu identificador propio.
- Firmas el .ipa en el workflow (por ejemplo con fastlane o `codesign` en el runner de macOS) y lo subes a TestFlight.

## Pendiente de probar

Este código está escrito sin poder compilarlo (no hay Xcode aquí). Es probable que haya que
ajustar algún detalle al primer build. Cosas a mirar en el iPhone: márgenes del notch/barra
inferior en Qt 6.8, y si el buffer de audio (`kPreferredBufferFrames`) hace falta subirlo.
