/*
:TEST-ID tests.embedding.frontend.mat4-type-file-method
:TEST-CONTEXT dec.embedding.public-wisp-frontend,monad.type-file-methods
:TEST-PURPOSE Prove the public compiler frontend parses a Wisp Mat4 type-file module and assigns top-level methods to its filename stem.
:TEST-ATOM atom.embedding.50.frontend.mat4-type-file-method
:TEST-EXPECT Mat4.mon parses without diagnostics and publishes Mat4.identity in the source environment
:TEST-MENU-PATH embedding/branches/frontend/atom.embedding.50.frontend.mat4-type-file-method
*/
#include <monad/compiler.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    static const char source_text[] =
        "module Mat4 [identity]\n"
        "\n"
        "data Mat4 = Mat4 Int\n"
        "\n"
        "method identity :: Mat4 -> Mat4\n"
        "  value -> value\n";
    monad_compiler_session_t *session = NULL;
    monad_compiler_source_t *source = NULL;
    monad_compiler_diagnostic_set_t *diagnostics = NULL;
    monad_compiler_environment_t *environment = NULL;
    monad_compiler_source_descriptor_t descriptor;
    monad_error_t error;

    assert(monad_compiler_session_create(&session, &error) == MONAD_OK);
    monad_compiler_source_descriptor_init(&descriptor);
    descriptor.name = "Mat4.mon";
    descriptor.bytes = source_text;
    descriptor.byte_count = sizeof(source_text) - 1;
    descriptor.version = 42;
    assert(monad_compiler_source_create(&descriptor, &source, &error) ==
           MONAD_OK);
    assert(monad_compiler_analyze_source(
               session, source, &diagnostics, &environment, &error) ==
           MONAD_OK);
    assert(monad_compiler_diagnostic_count(diagnostics) == 0);
    assert(environment);
    assert(monad_compiler_environment_find_name(environment,
                                                "Mat4.identity"));

    monad_compiler_environment_destroy(environment);
    monad_compiler_diagnostic_set_destroy(diagnostics);
    monad_compiler_source_destroy(source);
    monad_compiler_session_destroy(session);
    puts("Mat4 type-file Wisp method parsed and associated by filename");
    return 0;
}
