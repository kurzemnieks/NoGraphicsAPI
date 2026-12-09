set(shader ${CMAKE_CURRENT_SOURCE_DIR}/two_windows.slang)
set(shader_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(vertex_code ${shader_dir}/two_windows.vert.${NOGRAPHICSAPI_SHADER_EXTENSION})
set(fragment_code ${shader_dir}/two_windows.frag.${NOGRAPHICSAPI_SHADER_EXTENSION})

NoGraphicsAPI_compile_slang(${vertex_code} ${shader} vertexMain vertex)
NoGraphicsAPI_compile_slang(${fragment_code} ${shader} fragmentMain fragment)

NoGraphicsAPI_add_example(example_two_windows
    two_windows.cpp
    ${shader}
    ${vertex_code}
    ${fragment_code}
)
target_compile_definitions(example_two_windows PRIVATE
    NOGRAPHICSAPI_VERTEX_SHADER_PATH="${vertex_code}"
    NOGRAPHICSAPI_FRAGMENT_SHADER_PATH="${fragment_code}"
)
