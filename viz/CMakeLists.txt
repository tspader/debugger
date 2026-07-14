find_program(WASM_CC clang REQUIRED HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)

set(VIZ_OUT ${STORE}/viz)
set(VIZ_MODULES "")

function(viz_module name)
  set(wasm ${VIZ_OUT}/${name}.wasm)
  add_custom_command(
    OUTPUT ${wasm}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${VIZ_OUT}
    COMMAND ${WASM_CC} --target=wasm32 -nostdlib -fno-builtin -O2 -Wl,--no-entry
            -I ${SOURCE_ROOT}/sp
            -o ${wasm} ${CMAKE_CURRENT_SOURCE_DIR}/${name}.c
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${name}.c ${CMAKE_CURRENT_SOURCE_DIR}/viz.h ${SOURCE_ROOT}/sp/sp.h
    COMMENT "viz: ${name}.wasm"
  )
  list(APPEND VIZ_MODULES ${wasm})
  set(VIZ_MODULES ${VIZ_MODULES} PARENT_SCOPE)
endfunction()

viz_module(sp_str)
viz_module(sp_da)

add_custom_target(viz_modules ALL DEPENDS ${VIZ_MODULES})
