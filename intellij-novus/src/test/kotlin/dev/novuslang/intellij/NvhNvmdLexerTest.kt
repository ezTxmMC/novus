package dev.novuslang.intellij

import com.intellij.lexer.Lexer
import com.intellij.psi.tree.IElementType
import dev.novuslang.intellij.syntax.NovusTokenTypes
import dev.novuslang.intellij.syntax.NvhLexer
import dev.novuslang.intellij.syntax.NvmdLexer
import org.junit.jupiter.api.Assertions.assertTrue
import org.junit.jupiter.api.Test

class NvhNvmdLexerTest {
    private fun lexAll(lexer: Lexer, code: String): List<Pair<IElementType, String>> {
        lexer.start(code, 0, code.length, 0)
        val tokens = mutableListOf<Pair<IElementType, String>>()
        while (lexer.tokenType != null) {
            val type = lexer.tokenType!!
            tokens.add(type to code.substring(lexer.tokenStart, lexer.tokenEnd))
            lexer.advance()
        }
        return tokens
    }

    @Test
    fun lexesNvhHeaderDirectivesAndComponentTags() {
        val nvh = """
            <?nv
            prop string label = "Go"
            ref integer count = 0
            ?>
            <Card title={label}>
                {#if count > 0}
                <button @click="bump" class:active={count > 0} bind="label">Hi</button>
                {/if}
            </Card>
        """.trimIndent()
        val tokens = lexAll(NvhLexer(), nvh)
        assertTrue(tokens.any { it.first == NovusTokenTypes.TEMPLATE_MARKER && it.second == "<?nv" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.KEYWORD && it.second == "prop" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.COMPONENT_TAG && it.second == "<Card" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.KEYWORD && it.second == "{#if count > 0}" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.DIRECTIVE && it.second == "@click" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.DIRECTIVE && it.second == "class:active" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.DIRECTIVE && it.second == "bind" })
    }

    @Test
    fun lexesNvmdFrontmatterHeadingsFencesAndComponents() {
        val nvmd = """
            ---
            title: "Guide"
            slug: "guide"
            ---
            <?nv
            prop integer level = 1
            ?>
            # {title}
            :::tip Note
            ```nv
            println "hi"
            ```
            <Callout type="tip">Body</Callout>
        """.trimIndent()
        val tokens = lexAll(NvmdLexer(), nvmd)
        assertTrue(tokens.any { it.first == NovusTokenTypes.FRONTMATTER_KEY && it.second == "title" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.KEYWORD && it.second == "prop" })
        assertTrue(tokens.any { it.first == NovusTokenTypes.MARKDOWN_HEADING && it.second.startsWith("# ") })
        assertTrue(tokens.any { it.first == NovusTokenTypes.DIRECTIVE && it.second.startsWith(":::tip") })
        assertTrue(tokens.any { it.first == NovusTokenTypes.MARKDOWN_CODE && it.second.contains("println") })
        assertTrue(tokens.any { it.first == NovusTokenTypes.COMPONENT_TAG && it.second.contains("Callout") })
    }
}
