package dev.novuslang.intellij.syntax

import com.intellij.lexer.LexerBase
import com.intellij.psi.tree.IElementType

private const val STATE_TEMPLATE = 0
private const val STATE_NV_ISLAND = 1
private const val STATE_TAG = 2

class NvhLexer : LexerBase() {
    private val novusLexer = NovusLexer()
    private var buffer: CharSequence = ""
    private var endOffset: Int = 0
    private var tokenStart: Int = 0
    private var tokenEnd: Int = 0
    private var tokenType: IElementType? = null
    private var state: Int = STATE_TEMPLATE

    override fun start(buffer: CharSequence, startOffset: Int, endOffset: Int, initialState: Int) {
        this.buffer = buffer
        this.endOffset = endOffset
        this.tokenStart = startOffset
        this.tokenEnd = startOffset
        this.tokenType = null
        this.state = initialState
        advance()
    }

    override fun getState(): Int = state
    override fun getTokenType(): IElementType? = tokenType
    override fun getTokenStart(): Int = tokenStart
    override fun getTokenEnd(): Int = tokenEnd
    override fun getBufferSequence(): CharSequence = buffer
    override fun getBufferEnd(): Int = endOffset

    override fun advance() {
        if (tokenEnd >= endOffset) {
            tokenStart = endOffset
            tokenType = null
            return
        }
        tokenStart = tokenEnd
        when (state) {
            STATE_NV_ISLAND -> advanceIsland()
            STATE_TAG -> advanceTag()
            else -> advanceTemplate()
        }
    }

    private fun advanceIsland() {
        if (LexerScan.startsWith(buffer, endOffset, tokenStart, "?>")) {
            tokenEnd = tokenStart + 2
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = STATE_TEMPLATE
            return
        }
        val close = LexerScan.indexOf(buffer, endOffset, tokenStart, "?>")
        val sliceEnd = if (close >= 0) close else endOffset
        novusLexer.start(buffer, tokenStart, sliceEnd, 0)
        tokenEnd = novusLexer.tokenEnd.coerceAtLeast(tokenStart + 1)
        tokenType = novusLexer.tokenType ?: NovusTokenTypes.BAD_CHARACTER
    }

    private fun advanceTag() {
        val ch = buffer[tokenStart]
        if (ch.isWhitespace()) {
            tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart) { it.isWhitespace() }
            tokenType = NovusTokenTypes.WHITE_SPACE
            return
        }
        if (LexerScan.startsWith(buffer, endOffset, tokenStart, "/>")) {
            tokenEnd = tokenStart + 2
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = STATE_TEMPLATE
            return
        }
        if (ch == '>') {
            tokenEnd = tokenStart + 1
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = STATE_TEMPLATE
            return
        }
        if (ch == '"' || ch == '\'') {
            tokenEnd = LexerScan.skipQuoted(buffer, endOffset, tokenStart + 1, ch)
            tokenType = NovusTokenTypes.STRING
            return
        }
        if (ch == '{') {
            tokenEnd = LexerScan.skipBalancedBraces(buffer, endOffset, tokenStart)
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            return
        }
        if (ch == '=') {
            tokenEnd = tokenStart + 1
            tokenType = NovusTokenTypes.OPERATOR
            return
        }
        if (ch == '@' || ch.isLetter() || ch == '_') {
            tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart + 1) { it.isLetterOrDigit() || it in "-_:." }
            val attr = buffer.subSequence(tokenStart, tokenEnd).toString()
            tokenType = if (attr.startsWith("@") || attr == "bind" || attr.contains(":")) {
                NovusTokenTypes.DIRECTIVE
            } else {
                NovusTokenTypes.ATTRIBUTE_NAME
            }
            return
        }
        tokenEnd = tokenStart + 1
        tokenType = NovusTokenTypes.TEMPLATE_TEXT
    }

    private fun advanceTemplate() {
        val ch = buffer[tokenStart]
        if (LexerScan.startsWith(buffer, endOffset, tokenStart, "<?nv") || LexerScan.startsWith(buffer, endOffset, tokenStart, "<?=")) {
            tokenEnd = tokenStart + if (buffer[tokenStart + 2] == 'n') 4 else 3
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = STATE_NV_ISLAND
            return
        }
        if (LexerScan.startsWith(buffer, endOffset, tokenStart, "<!--")) {
            val end = LexerScan.indexOf(buffer, endOffset, tokenStart + 4, "-->")
            tokenEnd = if (end >= 0) end + 3 else endOffset
            tokenType = NovusTokenTypes.BLOCK_COMMENT
            return
        }
        if (ch == '{') {
            tokenEnd = LexerScan.skipBalancedBraces(buffer, endOffset, tokenStart)
            val text = buffer.subSequence(tokenStart, tokenEnd).toString()
            tokenType = if (text.startsWith("{#") || text.startsWith("{:") || text.startsWith("{/") || text.startsWith("{@")) {
                NovusTokenTypes.KEYWORD
            } else {
                NovusTokenTypes.TEMPLATE_MARKER
            }
            return
        }
        if (ch == '<' && tokenStart + 1 < endOffset) {
            val offset = if (buffer[tokenStart + 1] == '/') tokenStart + 2 else tokenStart + 1
            if (offset < endOffset && buffer[offset].isLetter()) {
                tokenEnd = LexerScan.skipWhile(buffer, endOffset, offset + 1) { it.isLetterOrDigit() || it in "-_." }
                tokenType = if (buffer[offset].isUpperCase()) NovusTokenTypes.COMPONENT_TAG else NovusTokenTypes.TAG_NAME
                state = STATE_TAG
                return
            }
        }
        tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart + 1) { it != '{' && it != '<' }
        tokenType = NovusTokenTypes.TEMPLATE_TEXT
    }
}
