Pruebas del motor de audio (no forman parte de la app; no estan en el CMakeLists).

limiter_test.cpp, synth_click_test.cpp   Solo C++ estandar. Desde la carpeta del proyecto:
    g++ -std=c++20 -O2 -I src tests/limiter_test.cpp -o limiter_test
    g++ -std=c++20 -O2 -I src tests/synth_click_test.cpp src/engine/fxstation/groovesynth.cpp -o click_test

engine_test.cpp, mute_test.cpp           Motor completo sin pantalla; necesitan Qt6 Core y los
    archivos moc_*.cpp generados con moc a partir de las cabeceras (control/controlobject.h,
    control/persistentstate.h y engine/fxstation/{fxstation,fxstationinstruments,groovestation}.h).
    Compilar junto con control/controlobject.cpp y engine/fxstation/*.cpp y enlazar con Qt6Core.
    engine_test acepta "dense" o "normal" como argumento.
