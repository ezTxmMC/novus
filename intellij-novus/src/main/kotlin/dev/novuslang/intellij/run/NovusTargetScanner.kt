package dev.novuslang.intellij.run

enum class TargetKind {
    MAIN, TEST, SCRIPT, COMPONENT
}

data class RunnableTarget(
    val kind: TargetKind,
    val line: Int,
    val name: String? = null
)

object NovusTargetScanner {
    private val MAIN_DECL = Regex("""^\s*(?:async\s+)?method\s+main(?:\s*\([^)]*\))?(?:\s*:\s*[\w<>\[\],\s]+)?\s*(?:\{|$)""")
    private val TEST_DECL = Regex("""^\s*method\s+(test[A-Za-z0-9_]*)\s*(?:\(\s*\))?(?:\s*:\s*[\w<>\[\],\s]+)?\s*(?:\{|$)""")
    private val TOP_EXEC = Regex("""^\s*(?:println|print|eprintln|for|while|if|try|defer)\b""")
    private val TOP_CALL = Regex("""^\s*[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*\s*\(""")
    private val DECL_START = Regex("""^\s*(?:package|import|extern|define|method|async|var|final|private|public|protected|static|abstract|c\s*\{|cpp\s*\{|@)""")

    fun isTestFileName(fileName: String): Boolean {
        val base = fileName.substringAfterLast('/').substringAfterLast('\\')
        return base.endsWith("_test.nv") || (base.startsWith("test_") && base.endsWith(".nv"))
    }

    fun isManifestFileName(fileName: String): Boolean {
        val base = fileName.substringAfterLast('/').substringAfterLast('\\')
        return base == "project.nv"
    }

    fun scan(text: String, fileName: String): List<RunnableTarget> {
        val lower = fileName.lowercase()
        if (lower.endsWith(".nvh") || lower.endsWith(".nvmd")) {
            return listOf(RunnableTarget(TargetKind.COMPONENT, 0))
        }
        if (!lower.endsWith(".nv") || isManifestFileName(fileName)) {
            return emptyList()
        }
        val lines = text.split(Regex("""\r?\n"""))
        val isTest = isTestFileName(fileName)
        val targets = mutableListOf<RunnableTarget>()
        val blockState = BooleanArray(1)
        var depth = 0
        var hasMain = false
        var hasTopExec = lines.firstOrNull()?.startsWith("#!") == true
        var firstExecLine = if (hasTopExec) 0 else -1

        for (i in lines.indices) {
            val raw = lines[i]
            if (i == 0 && raw.startsWith("#!")) continue
            val cleaned = stripCommentsAndLiterals(raw, blockState)
            val trimmed = cleaned.trim()

            if (depth == 0 && trimmed.isNotEmpty()) {
                when {
                    MAIN_DECL.containsMatchIn(cleaned) -> {
                        hasMain = true
                        targets.add(RunnableTarget(TargetKind.MAIN, i, "main"))
                    }
                    isTest -> {
                        val match = TEST_DECL.find(cleaned)
                        if (match != null) {
                            targets.add(RunnableTarget(TargetKind.TEST, i, match.groupValues[1]))
                        }
                    }
                    !DECL_START.containsMatchIn(cleaned) && (TOP_EXEC.containsMatchIn(cleaned) || TOP_CALL.containsMatchIn(cleaned)) -> {
                        hasTopExec = true
                        if (firstExecLine < 0) firstExecLine = i
                    }
                }
            }
            depth = maxOf(0, depth + braceDelta(cleaned))
        }

        if (!hasMain && !isTest && hasTopExec && targets.isEmpty()) {
            targets.add(RunnableTarget(TargetKind.SCRIPT, maxOf(0, firstExecLine)))
        }
        return targets
    }

    private fun stripCommentsAndLiterals(line: String, inBlock: BooleanArray): String {
        val out = StringBuilder(line.length)
        var inStr = false
        var inChar = false
        var i = 0
        while (i < line.length) {
            val ch = line[i]
            val next = if (i + 1 < line.length) line[i + 1] else '\u0000'
            if (inBlock[0]) {
                if (ch == '*' && next == '/') {
                    inBlock[0] = false
                    i += 2
                    continue
                }
                i++
                continue
            }
            if (inStr) {
                if (ch == '\\') { i += 2; continue }
                if (ch == '"') inStr = false
                i++
                continue
            }
            if (inChar) {
                if (ch == '\\') { i += 2; continue }
                if (ch == '\'') inChar = false
                i++
                continue
            }
            if (ch == '/' && next == '/') break
            if (ch == '/' && next == '*') { inBlock[0] = true; i += 2; continue }
            if (ch == '"') { inStr = true; i++; continue }
            if (ch == '\'') { inChar = true; i++; continue }
            out.append(ch)
            i++
        }
        return out.toString()
    }

    private fun braceDelta(cleaned: String): Int {
        var delta = 0
        for (ch in cleaned) {
            if (ch == '{') delta++
            if (ch == '}') delta--
        }
        return delta
    }
}
