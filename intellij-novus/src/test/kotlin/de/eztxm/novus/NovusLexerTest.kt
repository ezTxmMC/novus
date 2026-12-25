package de.eztxm.novus

import com.intellij.psi.tree.IElementType
import de.eztxm.novus.syntax.NovusLexer
import de.eztxm.novus.syntax.NovusTokenTypes
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test

class NovusLexerTest {
    private fun lexAll(code: String): List<Pair<IElementType, String>> {
        val lexer = NovusLexer()
        lexer.start(code, 0, code.length, 0)
        val tokens = mutableListOf<Pair<IElementType, String>>()
        while (lexer.tokenType != null) {
            val type = lexer.tokenType!!
            val text = code.substring(lexer.tokenStart, lexer.tokenEnd)
            if (type != NovusTokenTypes.WHITE_SPACE) {
                tokens.add(type to text)
            }
            lexer.advance()
        }
        return tokens
    }

    @Test
    fun lexesModernNovusSyntaxAndOperators() {
        val code = """
            #!/usr/bin/env novusc
            package main
            import cpp "<hip/hip_runtime.h>" as hip
            /// doc comment
            @Kernel
            define macro log(msg) {
                println msg
            }
            define class Vec {
                private final float32 x: get, set
                method main {
                    var n = 0xFF
                    var ok = true && null == null
                    var v = a?.b ?? (0..=10)
                }
            }
        """.trimIndent()
        val tokens = lexAll(code)
        assertTrue(tokens.any { it.first == NovusTokenTypes.SHEBANG && it.second.startsWith("#!") })
        assertTrue(tokens.any { it.first == NovusTokenTypes.DOC_COMMENT })
        assertTrue(tokens.any { it.first == NovusTokenTypes.ANNOTATION && it.second == "@Kernel" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.KEYWORD && it.second == "define" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.KEYWORD && it.second == "macro" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.PRIMITIVE_TYPE && it.second == "float32" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.TYPE_NAME && it.second == "Vec" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.NUMBER && it.second == "0xFF" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.BOOLEAN && it.second == "true" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.NULL_LITERAL && it.second == "null" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.OPERATOR && it.second == "?." })
        assertTrue(tokens.any { it.first == NovusTokenTypes.OPERATOR && it.second == "??" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.OPERATOR && it.second == "..=" })
    }

    @Test
    fun lexesManifestDirectivesIncludingMultiModuleAndNvhExtensions() {
        val manifest = """
            project "acme-ws"
            version "1.0.0"
            module "core"
            parent "root" ".."
            extension "ui" "./ext"
            nvhext ".nvdoc" "translate.nv"
            nvhdirective "tooltip" "ui.tooltip"
            nvhimport "ui/directives"
            nvhhead "<meta name=\"x\">"
            nvhstyle "ext.css"
            nvhscript "ext.js"
        """.trimIndent()
        val directives = lexAll(manifest)
            .filter { it.first == NovusTokenTypes.MANIFEST_DIRECTIVE }
            .map { it.second }
        assertEquals(
            listOf("project", "version", "module", "parent", "extension", "nvhext", "nvhdirective", "nvhimport", "nvhhead", "nvhstyle", "nvhscript"),
            directives
        )
    }
}
