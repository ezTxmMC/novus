package dev.novuslang.intellij.syntax

import com.intellij.lexer.LexerBase
import com.intellij.psi.tree.IElementType

class NovusLexer : LexerBase() {
    private var buffer: CharSequence = ""
    private var endOffset: Int = 0
    private var tokenStart: Int = 0
    private var tokenEnd: Int = 0
    private var tokenType: IElementType? = null

    override fun start(buffer: CharSequence, startOffset: Int, endOffset: Int, initialState: Int) {
        this.buffer = buffer
        this.endOffset = endOffset
        this.tokenStart = startOffset
        this.tokenEnd = startOffset
        this.tokenType = null
        advance()
    }

    override fun getState(): Int = 0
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
        val ch = buffer[tokenStart]
        if (ch.isWhitespace()) {
            tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart) { it.isWhitespace() }
            tokenType = NovusTokenTypes.WHITE_SPACE
            return
        }
        if (tokenStart == 0 && ch == '#' && peek(1) == '!') {
            tokenEnd = LexerScan.findLineEnd(buffer, endOffset, tokenStart + 2)
            tokenType = NovusTokenTypes.SHEBANG
            return
        }
        if (ch == '/' && peek(1) == '/') {
            tokenEnd = LexerScan.findLineEnd(buffer, endOffset, tokenStart + 2)
            tokenType = if (peek(2) == '/') NovusTokenTypes.DOC_COMMENT else NovusTokenTypes.LINE_COMMENT
            return
        }
        if (ch == '/' && peek(1) == '*') {
            val close = LexerScan.indexOf(buffer, endOffset, tokenStart + 2, "*/")
            tokenEnd = if (close >= 0) close + 2 else endOffset
            tokenType = if (peek(2) == '*' && peek(3) != '/') NovusTokenTypes.DOC_COMMENT else NovusTokenTypes.BLOCK_COMMENT
            return
        }
        if (ch == '"' || ch == '\'') {
            tokenEnd = LexerScan.skipQuoted(buffer, endOffset, tokenStart + 1, ch, stopOnNewline = true)
            tokenType = if (ch == '"') NovusTokenTypes.STRING else NovusTokenTypes.CHAR
            return
        }
        if (ch == '@' && isIdentStart(peek(1))) {
            tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart + 1) { isIdentPart(it) }
            tokenType = NovusTokenTypes.ANNOTATION
            return
        }
        if (ch.isDigit()) {
            tokenEnd = skipNumber(tokenStart)
            tokenType = NovusTokenTypes.NUMBER
            return
        }
        if (isIdentStart(ch)) {
            tokenEnd = LexerScan.skipWhile(buffer, endOffset, tokenStart + 1) { isIdentPart(it) }
            tokenType = classifyWord(buffer.subSequence(tokenStart, tokenEnd).toString())
            return
        }
        lexSymbol(ch)
    }

    private fun lexSymbol(ch: Char) {
        val next = peek(1)
        if (ch == '.' && next == '.' && peek(2) == '=') {
            tokenEnd = tokenStart + 3
            tokenType = NovusTokenTypes.OPERATOR
            return
        }
        if (isTwoCharOp(ch, next)) {
            tokenEnd = tokenStart + 2
            tokenType = NovusTokenTypes.OPERATOR
            return
        }
        tokenEnd = tokenStart + 1
        tokenType = when (ch) {
            '{' -> NovusTokenTypes.LBRACE
            '}' -> NovusTokenTypes.RBRACE
            '(' -> NovusTokenTypes.LPAREN
            ')' -> NovusTokenTypes.RPAREN
            '[' -> NovusTokenTypes.LBRACKET
            ']' -> NovusTokenTypes.RBRACKET
            ',', ';', ':', '.' -> NovusTokenTypes.PUNCTUATION
            '+', '-', '*', '/', '%', '=', '!', '<', '>', '&', '|', '^', '~', '?' -> NovusTokenTypes.OPERATOR
            else -> NovusTokenTypes.BAD_CHARACTER
        }
    }

    private fun classifyWord(word: String): IElementType {
        if (word == "true" || word == "false") return NovusTokenTypes.BOOLEAN
        if (word == "null") return NovusTokenTypes.NULL_LITERAL
        if (word in NovusTokenTypes.MANIFEST_DIRECTIVES && isManifestDirectiveContext()) {
            return NovusTokenTypes.MANIFEST_DIRECTIVE
        }
        if (word in NovusTokenTypes.KEYWORDS) return NovusTokenTypes.KEYWORD
        if (word in NovusTokenTypes.PRIMITIVE_TYPES) return NovusTokenTypes.PRIMITIVE_TYPE
        if (word.isNotEmpty() && word[0].isUpperCase() && word.any { it.isLowerCase() }) {
            return NovusTokenTypes.TYPE_NAME
        }
        return NovusTokenTypes.IDENTIFIER
    }

    private fun isManifestDirectiveContext(): Boolean {
        var i = tokenStart - 1
        while (i >= 0 && (buffer[i] == ' ' || buffer[i] == '\t')) {
            i--
        }
        if (i >= 0 && buffer[i] != '\n' && buffer[i] != '\r') return false
        var j = tokenEnd
        while (j < endOffset && (buffer[j] == ' ' || buffer[j] == '\t')) {
            j++
        }
        return j < endOffset && buffer[j] == '"'
    }

    private fun skipNumber(start: Int): Int {
        var i = start
        if (buffer[i] == '0' && i + 1 < endOffset && buffer[i + 1] in "xXbB") {
            return LexerScan.skipWhile(buffer, endOffset, i + 2) { it.isDigit() || it in 'a'..'f' || it in 'A'..'F' || it == '_' }
        }
        i = LexerScan.skipWhile(buffer, endOffset, i) { it.isDigit() || it == '_' }
        if (i + 1 < endOffset && buffer[i] == '.' && buffer[i + 1].isDigit()) {
            i = LexerScan.skipWhile(buffer, endOffset, i + 1) { it.isDigit() || it == '_' }
        }
        if (i < endOffset && (buffer[i] == 'e' || buffer[i] == 'E')) {
            val expStart = if (i + 1 < endOffset && (buffer[i + 1] == '+' || buffer[i + 1] == '-')) i + 2 else i + 1
            i = LexerScan.skipWhile(buffer, endOffset, expStart) { it.isDigit() || it == '_' }
        }
        return i
    }

    private fun peek(delta: Int): Char {
        val index = tokenStart + delta
        return if (index in 0 until endOffset) buffer[index] else '\u0000'
    }

    private fun isIdentStart(ch: Char): Boolean = ch.isLetter() || ch == '_'
    private fun isIdentPart(ch: Char): Boolean = ch.isLetterOrDigit() || ch == '_'

    private fun isTwoCharOp(first: Char, second: Char): Boolean = when (first) {
        '=' -> second == '=' || second == '>'
        '!' -> second == '='
        '<' -> second == '=' || second == '<'
        '>' -> second == '=' || second == '>'
        '&' -> second == '&' || second == '='
        '|' -> second == '|' || second == '='
        '+' -> second == '=' || second == '+'
        '-' -> second == '=' || second == '-' || second == '>'
        '*', '/', '%', '^' -> second == '='
        '?' -> second == '?' || second == '.'
        '.' -> second == '.'
        else -> false
    }
}
