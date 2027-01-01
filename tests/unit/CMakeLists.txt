add_executable(test_engine
        main.cpp
        test_utf8.cpp
        test_telex.cpp
        test_syllable.cpp
        test_engine.cpp
        test_direct_output.cpp
)
target_link_libraries(test_engine PRIVATE engine)
add_test(NAME core COMMAND test_engine)
