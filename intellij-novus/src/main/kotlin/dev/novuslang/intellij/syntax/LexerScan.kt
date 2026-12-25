package dev.novuslang.intellij.syntax

internal object LexerScan {
    fun startsWith(buffer: CharSequence, endOffset: Int, offset: Int, prefix: String): Boolean {
        if (offset + prefix.length > endOffset) return false
        for (i in prefix.indices) {
            if (buffer[offset + i] != prefix[i]) return false
        }
        return true
    }

    fun indexOf(buffer: CharSequence, endOffset: Int, from: Int, needle: String): Int {
        var i = from
        val limit = endOffset - needle.length
        while (i <= limit) {
            if (startsWith(buffer, endOffset, i, needle)) return i
            i++
        }
        return -1
    }

    fun indexOfOnLine(buffer: CharSequence, endOffset: Int, from: Int, target: Char): Int {
        var i = from
        while (i < endOffset && buffer[i] != '\n') {
            if (buffer[i] == target) return i
            i++
        }
        return -1
    }

    fun findLineEnd(buffer: CharSequence, endOffset: Int, start: Int): Int {
        var i = start
        while (i < endOffset && buffer[i] != '\n' && buffer[i] != '\r') i++
        return i
    }

    fun skipNewline(buffer: CharSequence, endOffset: Int, start: Int): Int {
        var i = start
        if (i < endOffset && buffer[i] == '\r') i++
        if (i < endOffset && buffer[i] == '\n') i++
        return i
    }

    fun skipQuoted(buffer: CharSequence, endOffset: Int, start: Int, quote: Char, stopOnNewline: Boolean = false): Int {
        var i = start
        while (i < endOffset) {
            val ch = buffer[i]
            if (ch == '\\' && i + 1 < endOffset) {
                i += 2
                continue
            }
            if (ch == quote) return i + 1
            if (stopOnNewline && ch == '\n') return i
            i++
        }
        return endOffset
    }

    fun skipBalancedBraces(buffer: CharSequence, endOffset: Int, start: Int, stopOnNewline: Boolean = false): Int {
        var depth = 0
        var i = start
        while (i < endOffset) {
            val ch = buffer[i]
            if (stopOnNewline && ch == '\n') return i
            if (ch == '"' || ch == '\'') {
                i = skipQuoted(buffer, endOffset, i + 1, ch, stopOnNewline)
                continue
            }
            if (ch == '{') depth++
            if (ch == '}') {
                depth--
                if (depth <= 0) return i + 1
            }
            i++
        }
        return endOffset
    }

    inline fun skipWhile(buffer: CharSequence, endOffset: Int, start: Int, predicate: (Char) -> Boolean): Int {
        var i = start
        while (i < endOffset && predicate(buffer[i])) i++
        return i
    }
}
