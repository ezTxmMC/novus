package dev.novuslang.intellij.syntax

import com.intellij.lexer.LexerBase
import com.intellij.psi.tree.IElementType

private const val NVMD_BODY = 0
private const val NVMD_FRONTMATTER = 1
private const val NVMD_NV_HEADER = 2
private const val NVMD_FENCE = 3

class NvmdLexer : LexerBase() {
    private val novusLexer = NovusLexer()
    private var buffer: CharSequence = ""
    private var endOffset: Int = 0
    private var tokenStart: Int = 0
    private var tokenEnd: Int = 0
    private var tokenType: IElementType? = null
    private var state: Int = NVMD_BODY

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
            NVMD_FRONTMATTER -> advanceFrontmatter()
            NVMD_NV_HEADER -> advanceHeader()
            NVMD_FENCE -> advanceFence()
            else -> advanceBody()
        }
    }

    private fun advanceFrontmatter() {
        if (buffer[tokenStart] == '\n' || buffer[tokenStart] == '\r') {
            tokenEnd = LexerScan.skipNewline(buffer, endOffset, tokenStart)
            tokenType = NovusTokenTypes.WHITE_SPACE
            return
        }
        val lineEnd = LexerScan.findLineEnd(buffer, endOffset, tokenStart)
        val line = buffer.subSequence(tokenStart, lineEnd).toString()
        if (line.trim() == "---") {
            tokenEnd = lineEnd
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = NVMD_BODY
            return
        }
        val colon = line.indexOf(':')
        if (colon > 0) {
            tokenEnd = tokenStart + colon
            tokenType = NovusTokenTypes.FRONTMATTER_KEY
            return
        }
        tokenEnd = lineEnd
        tokenType = if (buffer[tokenStart] == ':') NovusTokenTypes.STRING else NovusTokenTypes.TEMPLATE_TEXT
    }

    private fun advanceHeader() {
        if (LexerScan.startsWith(buffer, endOffset, tokenStart, "?>")) {
            tokenEnd = tokenStart + 2
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = NVMD_BODY
            return
        }
        val close = LexerScan.indexOf(buffer, endOffset, tokenStart, "?>")
        val sliceEnd = if (close >= 0) close else endOffset
        novusLexer.start(buffer, tokenStart, sliceEnd, 0)
        tokenEnd = novusLexer.tokenEnd.coerceAtLeast(tokenStart + 1)
        tokenType = novusLexer.tokenType ?: NovusTokenTypes.BAD_CHARACTER
    }

    private fun advanceFence() {
        val lineEnd = LexerScan.findLineEnd(buffer, endOffset, tokenStart)
        val trimmed = buffer.subSequence(tokenStart, lineEnd).toString().trim()
        tokenEnd = if (lineEnd < endOffset) LexerScan.skipNewline(buffer, endOffset, lineEnd) else lineEnd
        tokenType = NovusTokenTypes.MARKDOWN_CODE
        if (trimmed.startsWith("```") || trimmed.startsWith("~~~")) {
            state = NVMD_BODY
        }
    }

    private fun advanceBody() {
        val ch = buffer[tokenStart]
        if (ch == '\n' || ch == '\r') {
            tokenEnd = LexerScan.skipNewline(buffer, endOffset, tokenStart)
            tokenType = NovusTokenTypes.WHITE_SPACE
            return
        }
        val lineStart = tokenStart == 0 || buffer[tokenStart - 1] == '\n'
        if (tokenStart == 0 && LexerScan.startsWith(buffer, endOffset, 0, "---") && LexerScan.findLineEnd(buffer, endOffset, 0) == 3) {
            tokenEnd = 3
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = NVMD_FRONTMATTER
            return
        }
        if (LexerScan.startsWith(buffer, endOffset, tokenStart, "<?nv")) {
            tokenEnd = tokenStart + 4
            tokenType = NovusTokenTypes.TEMPLATE_MARKER
            state = NVMD_NV_HEADER
            return
        }
        if (lineStart && (LexerScan.startsWith(buffer, endOffset, tokenStart, "```") || LexerScan.startsWith(buffer, endOffset, tokenStart, "~~~"))) {
            val lineEnd = LexerScan.findLineEnd(buffer, endOffset, tokenStart)
            tokenEnd = if (lineEnd < endOffset) LexerScan.skipNewline(buffer, endOffset, lineEnd) else lineEnd
            tokenType = NovusTokenTypes.MARKDOWN_CODE
            state = NVMD_FENCE
            return
        }
        if (lineStart && (ch == '#' || LexerScan.startsWith(buffer, endOffset, tokenStart, ":::"))) {
            tokenEnd = LexerScan.findLineEnd(buffer, endOffset, tokenStart)
            tokenType = if (ch == '#') NovusTokenTypes.MARKDOWN_HEADING else NovusTokenTypes.DIRECTIVE
            return
        }
        if (ch == '`') {
            val close = LexerScan.indexOfOnLine(buffer, endOffset, tokenStart + 1, '`')
            tokenEnd = if (close >= 0) close + 1 else tokenStart + 1
            tokenType = NovusTokenTypes.MARKDOWN_CODE
            return
        }
        if (ch == '{') {
            tokenEnd = LexerScan.skipBalancedBraces(buffer, endOffset, tokenStart, stopOnNewline = true)
            val text = buffer.subSequence(tokenStart, tokenEnd).toString()
            tokenType = if (text.startsWith("{#") || text.startsWith("{:") || text.startsWith("{/") || text.startsWith("{@")) {
                NovusTokenTypes.KEYWORD
            } else {
                NovusTokenTypes.TEMPLATE_MARKER
            }
            return
        }
        if (ch == '<' && tokenStart + 1 < endOffset) {
            val idx = if (buffer[tokenStart + 1] == '/') tokenStart + 2 else tokenStart + 1
            if (idx < endOffset && buffer[idx].isUpperCase()) {
                val close = LexerScan.indexOfOnLine(buffer, endOffset, idx, '>')
                tokenEnd = if (close >= 0) close + 1 else LexerScan.findLineEnd(buffer, endOffset, tokenStart)
                tokenType = NovusTokenTypes.COMPONENT_TAG
                return
            }
        }
        tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart + 1) { it != '\n' && it != '{' && it != '`' && it != '<' }
        tokenType = NovusTokenTypes.TEMPLATE_TEXT
    }
}
