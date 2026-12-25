package dev.novuslang.intellij.syntax

import com.intellij.openapi.editor.colors.TextAttributesKey
import com.intellij.openapi.fileTypes.SyntaxHighlighter
import com.intellij.openapi.options.colors.AttributesDescriptor
import com.intellij.openapi.options.colors.ColorDescriptor
import com.intellij.openapi.options.colors.ColorSettingsPage
import dev.novuslang.intellij.lang.NovusIcons
import javax.swing.Icon

class NovusColorSettingsPage : ColorSettingsPage {
    override fun getIcon(): Icon = NovusIcons.FILE
    override fun getHighlighter(): SyntaxHighlighter = NovusSyntaxHighlighter()
    override fun getAdditionalHighlightingTagToDescriptorMap(): Map<String, TextAttributesKey>? = null
    override fun getAttributeDescriptors(): Array<AttributesDescriptor> = DESCRIPTORS
    override fun getColorDescriptors(): Array<ColorDescriptor> = ColorDescriptor.EMPTY_ARRAY
    override fun getDisplayName(): String = "Novus"

    override fun getDemoText(): String = """
        #!/usr/bin/env novusc
        package main

        import json
        import cpp "<hip/hip_runtime.h>" as hip

        /// Computes the scaled sum of two values.
        @Deprecated{text="use fastSum", since="0.2"}
        define class Vector {
            private final float x: get, set
            private final float y: get, set

            method lengthSq(): float {
                return x * x + y * y
            }
        }

        method main(array<string> args) {
            var count = 0x2A
            var label = "Novus ${'$'}{count}"
            for (i in 0..=3) {
                println label
            }
        }
    """.trimIndent()

    companion object {
        private val DESCRIPTORS = arrayOf(
            AttributesDescriptor("Keyword", NovusHighlightKeys.KEYWORD),
            AttributesDescriptor("Primitive Type", NovusHighlightKeys.PRIMITIVE_TYPE),
            AttributesDescriptor("Type / Class Name", NovusHighlightKeys.TYPE_NAME),
            AttributesDescriptor("Manifest Directive (project.nv)", NovusHighlightKeys.MANIFEST_DIRECTIVE),
            AttributesDescriptor("Annotation", NovusHighlightKeys.ANNOTATION),
            AttributesDescriptor("Identifier", NovusHighlightKeys.IDENTIFIER),
            AttributesDescriptor("Number", NovusHighlightKeys.NUMBER),
            AttributesDescriptor("String / Char", NovusHighlightKeys.STRING),
            AttributesDescriptor("Line Comment", NovusHighlightKeys.LINE_COMMENT),
            AttributesDescriptor("Block Comment", NovusHighlightKeys.BLOCK_COMMENT),
            AttributesDescriptor("Doc Comment", NovusHighlightKeys.DOC_COMMENT),
            AttributesDescriptor("Operator", NovusHighlightKeys.OPERATOR),
            AttributesDescriptor("Braces", NovusHighlightKeys.BRACES),
            AttributesDescriptor("Parentheses", NovusHighlightKeys.PARENTHESES),
            AttributesDescriptor("Brackets", NovusHighlightKeys.BRACKETS),
            AttributesDescriptor("Template Tag / Marker (.nvh/.nvmd)", NovusHighlightKeys.TEMPLATE_MARKER),
            AttributesDescriptor("Component Tag (.nvh/.nvmd)", NovusHighlightKeys.COMPONENT_TAG),
            AttributesDescriptor("Directive (@event, bind, class:)", NovusHighlightKeys.DIRECTIVE),
            AttributesDescriptor("Markdown Heading (.nvmd)", NovusHighlightKeys.MARKDOWN_HEADING)
        )
    }
}
