package dev.novuslang.intellij

import dev.novuslang.intellij.run.NovusTargetScanner
import dev.novuslang.intellij.run.RunnableTarget
import dev.novuslang.intellij.run.TargetKind
import org.junit.jupiter.api.Assertions.assertEquals
import org.junit.jupiter.api.Test

class NovusTargetScannerTest {
    @Test
    fun detectsTopLevelMainAndIgnoresClassMethodAndComments() {
        val source = """
            package main
            // method main { ignored }
            define class App {
                method main() { /* ignored */ }
            }
            method main(array<string> args): integer {
                c { char brace = '}'; (void)brace; }
                println "ok"
            }
        """.trimIndent()
        assertEquals(
            listOf(RunnableTarget(TargetKind.MAIN, 5, "main")),
            NovusTargetScanner.scan(source, "/p/main.nv")
        )
    }

    @Test
    fun detectsTestMethodsInTestFiles() {
        val source = """
            package main
            import test
            method testAdd() {
                test.assertEqual(1 + 1, 2, "add")
            }
            method helper() {}
            method testSub() {
                test.assertEqual(3 - 1, 2, "sub")
            }
        """.trimIndent()
        assertEquals(
            listOf(
                RunnableTarget(TargetKind.TEST, 2, "testAdd"),
                RunnableTarget(TargetKind.TEST, 6, "testSub")
            ),
            NovusTargetScanner.scan(source, "/p/math_test.nv")
        )
    }

    @Test
    fun detectsScriptsComponentsAndSkipsManifestAndLibraries() {
        assertEquals(
            listOf(RunnableTarget(TargetKind.SCRIPT, 0)),
            NovusTargetScanner.scan("#!/usr/bin/env novusc\nprintln \"hi\"\n", "/p/script.nv")
        )
        assertEquals(
            listOf(RunnableTarget(TargetKind.COMPONENT, 0)),
            NovusTargetScanner.scan("<div>Hello</div>\n", "/p/App.nvh")
        )
        assertEquals(
            listOf(RunnableTarget(TargetKind.COMPONENT, 0)),
            NovusTargetScanner.scan("---\ntitle: Docs\n---\n# Hi\n", "/p/Guide.nvmd")
        )
        assertEquals(emptyList<RunnableTarget>(), NovusTargetScanner.scan("project \"demo\"\n", "/p/project.nv"))
        assertEquals(emptyList<RunnableTarget>(), NovusTargetScanner.scan("package lib\nmethod helper(): integer { return 1 }\n", "/p/lib.nv"))
    }
}
