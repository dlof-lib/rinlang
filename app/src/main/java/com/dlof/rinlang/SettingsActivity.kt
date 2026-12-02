package com.dlof.rinlang

import android.content.Intent
import android.os.Bundle
import android.view.Gravity
import android.text.Editable
import android.text.TextWatcher
import android.view.View
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.Switch
import android.widget.TextView
import android.widget.Toast
import androidx.annotation.StringRes
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import kotlin.math.roundToInt

/**
 * مركز الإعدادات. كل الأقسام والصفوف معرَّفة في [buildSchema] فقط، والشاشة تبنيها من
 * item_setting_{section,switch,choice,slider,link}.xml — لا XML مكرَّر لكل إعداد، وإضافة إعداد جديد
 * سطر واحد هنا (مع نصوصه) بدل صف XML كامل + ربط يدوي في onCreate + تحديث يدوي في applyCurrentValuesToUi.
 *
 * ترتيب الأقسام: المحرر ← المساعدة أثناء الكتابة ← الحفظ ← التشغيل ← الواجهة ← المشاريع ← اللغة.
 */
class SettingsActivity : RinBaseActivity() {

    // ---- نموذج المخطط -----------------------------------------------------------------------

    companion object {
        /** يفتح الشاشة مباشرة على القسم الذي عنوانه هذا المورد (مثلاً settings_lt_section_title). */
        const val EXTRA_SECTION_TITLE = "section_title_res"
    }

    private class Option(val value: String, @StringRes val labelRes: Int = 0, val labelText: String? = null)

    private sealed class Row {
        class Section(@StringRes val title: Int) : Row()
        class Toggle(val key: String, @StringRes val title: Int, @StringRes val hint: Int) : Row()
        class Choice(
            @StringRes val title: Int,
            @StringRes val hint: Int?,
            val options: List<Option>,
            val read: () -> String,
            val write: (String) -> Unit,
            val onChanged: (() -> Unit)? = null
        ) : Row()
        object FontSize : Row()
        class Link(
            @androidx.annotation.DrawableRes val icon: Int,
            @StringRes val title: Int,
            @StringRes val hint: Int,
            val onClick: () -> Unit
        ) : Row()
    }

    private lateinit var container: LinearLayout
    private lateinit var categoriesBar: LinearLayout
    private lateinit var searchField: EditText
    private lateinit var emptyView: View
    /** -1 = كل الأقسام، وإلا فهرس القسم المختار في [groups]. */
    private var selectedCategory = -1
    private var query = ""
    private val schema: List<Row> by lazy { buildSchema() }

    /** المخطط مقسوماً إلى أقسام (عنوان + صفوفه) لبناء شريط الأقسام والتصفية. */
    private class Group(val section: Row.Section, val rows: List<Row>)

    private val groups: List<Group> by lazy {
        val out = ArrayList<Group>()
        var title: Row.Section? = null
        var rows = ArrayList<Row>()
        for (row in schema) {
            if (row is Row.Section) {
                title?.let { out.add(Group(it, rows)) }
                title = row; rows = ArrayList()
            } else rows.add(row)
        }
        title?.let { out.add(Group(it, rows)) }
        out
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_settings)
        RinLoading.startup(this, 650L)
        findViewById<TextView>(R.id.txtToolbarTitle).text = getString(R.string.settings_title)
        findViewById<View>(R.id.btnToolbarBack).setOnClickListener { finish() }

        container = findViewById(R.id.settingsContainer)
        categoriesBar = findViewById(R.id.settingsCategories)
        searchField = findViewById(R.id.settingsSearch)
        emptyView = findViewById(R.id.settingsEmpty)
        searchField.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, st: Int, c: Int, a: Int) {}
            override fun onTextChanged(s: CharSequence?, st: Int, b: Int, c: Int) {}
            override fun afterTextChanged(s: Editable?) {
                query = s?.toString()?.trim().orEmpty()
                render()
            }
        })
        findViewById<View>(R.id.btnResetDefaults).setOnClickListener {
            AppSettings.resetToDefaults(this)
            Toast.makeText(this, R.string.settings_reset_toast, Toast.LENGTH_SHORT).show()
            render()
            ThemeManager.apply(this)
        }
        intent.getIntExtra(EXTRA_SECTION_TITLE, 0).takeIf { it != 0 }?.let { res ->
            val idx = groups.indexOfFirst { it.section.title == res }
            if (idx >= 0) selectedCategory = idx
        }
        render()
    }

    // ---- المخطط: مصدر الحقيقة الوحيد لمحتوى الشاشة وترتيبها ---------------------------------

    private fun buildSchema(): List<Row> {
        val key = AppSettings.Key
        return listOf(
            Row.Section(R.string.settings_editor_section_title),
            Row.FontSize,
            Row.Toggle(key.LINE_NUMBERS, R.string.settings_show_line_numbers, R.string.settings_show_line_numbers_hint),
            Row.Choice(
                R.string.settings_tab_size, R.string.settings_tab_size_hint,
                options = listOf(2, 4, 8).map { Option(it.toString(), labelText = it.toString()) },
                read = { AppSettings.getTabSize(this).toString() },
                write = { AppSettings.setTabSize(this, it.toInt()) }
            ),
            Row.Toggle(key.SHOW_WHITESPACE, R.string.settings_whitespace, R.string.settings_whitespace_hint),
            Row.Toggle(key.CURRENT_LINE, R.string.settings_current_line, R.string.settings_current_line_hint),
            Row.Toggle(key.CONTAINER_STYLE, R.string.settings_container_style, R.string.settings_container_style_hint),
            Row.Toggle(key.SMOOTH_CURSOR, R.string.settings_smooth_cursor, R.string.settings_smooth_cursor_hint),

            // تصميم المحرر + حجم الصفحة + التنسيق (انظر EditorDesign / EditorThemeDesigner / CodeFormatter)
            Row.Section(R.string.settings_design_section_title),
            Row.Link(R.drawable.ic_rn_palette, R.string.settings_design_title, R.string.settings_design_hint) {
                EditorThemeDesigner.show(this)
            },
            Row.Choice(
                R.string.settings_page_guide, R.string.settings_page_guide_hint,
                options = EditorDesign.GUIDE_COLUMNS.map {
                    if (it == 0) Option(it.toString(), R.string.settings_page_guide_off) else Option(it.toString(), labelText = it.toString())
                },
                read = { EditorDesign.guideColumn(this).toString() },
                write = { EditorDesign.setGuideColumn(this, it.toInt()) }
            ),
            Row.Choice(
                R.string.settings_format_indent, R.string.settings_format_indent_hint,
                options = listOf(Option("spaces", R.string.settings_format_spaces), Option("tabs", R.string.settings_format_tabs)),
                read = { if (EditorDesign.isIndentWithTabs(this)) "tabs" else "spaces" },
                write = { EditorDesign.setIndentWithTabs(this, it == "tabs") }
            ),
            Row.Choice(
                R.string.settings_format_imports, R.string.settings_format_imports_hint,
                options = listOf(Option("off", R.string.settings_page_guide_off), Option("on", R.string.settings_format_imports_on)),
                read = { if (EditorDesign.isSortImports(this)) "on" else "off" },
                write = { EditorDesign.setSortImports(this, it == "on") }
            ),

            Row.Section(R.string.settings_assist_section_title),
            Row.Toggle(key.SYNTAX, R.string.settings_syntax, R.string.settings_syntax_hint),
            Row.Toggle(key.BRACKETS, R.string.settings_brackets, R.string.settings_brackets_hint),
            Row.Toggle(key.LIVE_DIAGNOSTICS, R.string.settings_live_diagnostics, R.string.settings_live_diagnostics_hint),
            Row.Toggle(key.AUTOCOMPLETE, R.string.settings_autocomplete, R.string.settings_autocomplete_hint),
            Row.Toggle(key.AUTO_CLOSE, R.string.settings_auto_close, R.string.settings_auto_close_hint),
            Row.Toggle(key.AUTO_INDENT, R.string.settings_auto_indent, R.string.settings_auto_indent_hint),

            Row.Section(R.string.settings_saving_section_title),
            Row.Toggle(key.SAVE_ON_PAUSE, R.string.settings_save_pause, R.string.settings_save_pause_hint),
            Row.Choice(
                R.string.settings_auto_save, R.string.settings_auto_save_hint,
                options = AppSettings.AUTO_SAVE_DELAYS_MS.map { ms ->
                    if (ms == 0) Option(ms.toString(), R.string.settings_off)
                    else Option(ms.toString(), labelText = getString(R.string.settings_seconds_format, ms / 1000))
                },
                read = { AppSettings.getAutoSaveDelayMs(this).toString() },
                write = { AppSettings.setAutoSaveDelayMs(this, it.toInt()) }
            ),
            Row.Toggle(key.CONFIRM_EXIT, R.string.settings_confirm_exit, R.string.settings_confirm_exit_hint),
            Row.Toggle(key.FORMAT_ON_SAVE, R.string.settings_format_save, R.string.settings_format_save_hint),
            Row.Toggle(key.TRIM_TRAILING, R.string.settings_trim_trailing, R.string.settings_trim_trailing_hint),
            Row.Toggle(key.FINAL_NEWLINE, R.string.settings_final_newline, R.string.settings_final_newline_hint),

            Row.Section(R.string.settings_run_section_title),
            Row.Toggle(key.AUTO_RUN, R.string.settings_auto_run, R.string.settings_auto_run_hint),
            Row.Toggle(key.CLEAR_CONSOLE_ON_RUN, R.string.settings_clear_console_on_run, R.string.settings_clear_console_on_run_hint),
            Row.Toggle(key.AUTO_OPEN_OUTPUT, R.string.settings_auto_open_output, R.string.settings_auto_open_output_hint),

            Row.Section(R.string.settings_bbr_section_title),
            Row.Toggle(key.BBR_AUTO, R.string.settings_bbr_auto, R.string.settings_bbr_auto_hint),
            Row.Toggle(key.BBR_ONLY_CHARGING, R.string.settings_bbr_only_charging, R.string.settings_bbr_only_charging_hint),

            Row.Section(R.string.settings_interface_section_title),
            Row.Choice(
                R.string.settings_theme_section_title, null,
                options = listOf(
                    Option(ThemeManager.SYSTEM, R.string.theme_system),
                    Option(ThemeManager.DARK, R.string.theme_dark),
                    Option(ThemeManager.LIGHT, R.string.theme_light)
                ),
                read = { AppSettings.getThemeMode(this) },
                write = { AppSettings.setThemeMode(this, it) },
                onChanged = { ThemeManager.apply(this); recreate() }
            ),
            Row.Choice(
                R.string.settings_layout_section_title, R.string.settings_layout_hint,
                options = listOf(
                    Option(AppSettings.LAYOUT_STANDARD, R.string.layout_standard),
                    Option(AppSettings.LAYOUT_FOCUS, R.string.layout_focus),
                    Option(AppSettings.LAYOUT_COMPACT, R.string.layout_compact)
                ),
                read = { AppSettings.getEditorLayout(this) },
                write = { AppSettings.setEditorLayout(this, it) }
            ),
            Row.Toggle(key.SHOW_TOOLBAR, R.string.settings_show_toolbar, R.string.settings_show_toolbar_hint),
            Row.Toggle(key.SHOW_CONSOLE, R.string.settings_show_console, R.string.settings_show_console_hint),
            Row.Toggle(key.KEEP_SCREEN_ON, R.string.settings_keep_screen_on, R.string.settings_keep_screen_on_hint),
            Row.Toggle(key.HAPTIC, R.string.settings_haptic, R.string.settings_haptic_hint),

            Row.Section(R.string.settings_projects_section_title),
            Row.Choice(
                R.string.settings_project_sort, null,
                options = listOf(
                    Option(AppSettings.SORT_RECENT, R.string.sort_recent),
                    Option(AppSettings.SORT_NAME, R.string.sort_name),
                    Option(AppSettings.SORT_TYPE, R.string.sort_type)
                ),
                read = { AppSettings.getProjectSort(this) },
                write = { AppSettings.setProjectSort(this, it) }
            ),

            // طرفية لينكس: حزمة مدمجة (تثبيت/حذف) + صفحة مستقلة بشكل Ubuntu + إعدادات كثيرة
            Row.Section(R.string.settings_lt_section_title),
            Row.Link(R.drawable.ic_rn_package, R.string.settings_lt_pack_title, R.string.settings_lt_pack_hint) {
                if (LinuxTerminalPack.isInstalled(this)) LinuxTerminalPack.confirmUninstall(this) { render() }
                else LinuxTerminalPack.confirmInstall(this) { render() }
            },
            Row.Link(R.drawable.ic_rn_nav_editor, R.string.settings_lt_open_title, R.string.settings_lt_open_hint) {
                LinuxTerminalPack.openTerminal(this)
            },
            Row.Toggle(key.LT_ENABLED, R.string.settings_lt_enabled, R.string.settings_lt_enabled_hint),
            Row.Toggle(key.LT_CHIPS, R.string.settings_lt_chips, R.string.settings_lt_chips_hint),
            Row.Toggle(key.LT_DEFAULT_NATIVE, R.string.settings_lt_default_native, R.string.settings_lt_default_native_hint),
            Row.Toggle(key.LT_TRANSLATE, R.string.settings_lt_translate, R.string.settings_lt_translate_hint),
            Row.Toggle(key.LT_TABCOMPLETE, R.string.settings_lt_tabcomplete, R.string.settings_lt_tabcomplete_hint),
            Row.Toggle(key.LT_HISTORY, R.string.settings_lt_history, R.string.settings_lt_history_hint),
            Row.Toggle(key.LT_RC, R.string.settings_lt_rc, R.string.settings_lt_rc_hint),
            Row.Toggle(key.LT_BANNER, R.string.settings_lt_banner, R.string.settings_lt_banner_hint),
            Row.Toggle(key.LT_MENUBAR, R.string.settings_lt_menubar, R.string.settings_lt_menubar_hint),
            Row.Toggle(key.LT_WINBTNS, R.string.settings_lt_winbtns, R.string.settings_lt_winbtns_hint),
            Row.Toggle(key.LT_KEYS, R.string.settings_lt_keys, R.string.settings_lt_keys_hint),
            Row.Toggle(key.LT_KEEP_SCREEN, R.string.settings_lt_keep_screen, R.string.settings_lt_keep_screen_hint),
            Row.Toggle(key.LT_HAPTIC, R.string.settings_lt_haptic, R.string.settings_lt_haptic_hint),
            Row.Choice(
                R.string.settings_lt_theme, R.string.settings_lt_theme_hint,
                options = listOf(
                    Option("ubuntu", R.string.lt_theme_ubuntu),
                    Option("classic", R.string.lt_theme_classic),
                    Option("solarized", R.string.lt_theme_solarized),
                    Option("dracula", R.string.lt_theme_dracula)
                ),
                read = { LinuxTerminalPrefs.theme(this) },
                write = { AppSettings.setRawString(this, key.LT_THEME, it) }
            ),
            Row.Choice(
                R.string.settings_lt_font, R.string.settings_lt_font_hint,
                options = LinuxTerminalPrefs.FONTS.map { Option(it, labelText = it) },
                read = { LinuxTerminalPrefs.fontSp(this).toInt().toString() },
                write = { AppSettings.setRawString(this, key.LT_FONT, it) }
            ),
            Row.Choice(
                R.string.settings_lt_prompt, R.string.settings_lt_prompt_hint,
                options = listOf(
                    Option("full", R.string.lt_prompt_full),
                    Option("short", R.string.lt_prompt_short),
                    Option("minimal", R.string.lt_prompt_minimal)
                ),
                read = { LinuxTerminalPrefs.prompt(this) },
                write = { AppSettings.setRawString(this, key.LT_PROMPT, it) }
            ),

            Row.Section(R.string.settings_language_section_title),
            Row.Link(R.drawable.ic_rn_globe, R.string.settings_language_current, R.string.settings_language_hint) {
                startActivity(Intent(this, LanguageActivity::class.java))
            },
            Row.Link(R.drawable.ic_rn_package, R.string.settings_packs_title, R.string.settings_packs_hint) {
                startActivity(Intent(this, ContentPacksActivity::class.java))
            },
            // مركز الأذونات: حالة الإشعارات وتثبيت التطبيقات وشرح سبب عدم الحاجة لإذن التخزين
            Row.Link(R.drawable.ic_rn_shield, R.string.settings_permissions_title, R.string.settings_permissions_hint) {
                com.dlof.rinlang.permissions.RinPermissions.showCenter(this)
            }
        )
    }

    // ---- البناء من المخطط -------------------------------------------------------------------

    private fun render() {
        renderCategories()
        container.removeAllViews()
        val q = query.lowercase()
        var shown = 0
        groups.forEachIndexed { index, group ->
            // أثناء البحث يشمل كل الأقسام؛ بدونه يُعرض القسم المختار فقط (أو الكل).
            if (q.isEmpty() && selectedCategory != -1 && selectedCategory != index) return@forEachIndexed
            val rows = if (q.isEmpty()) group.rows else group.rows.filter { searchText(it).lowercase().contains(q) }
            if (rows.isEmpty()) return@forEachIndexed
            container.addView(bindSection(group.section))
            for (row in rows) {
                container.addView(
                    when (row) {
                        is Row.Section -> bindSection(row)
                        is Row.Toggle -> bindToggle(row)
                        is Row.Choice -> bindChoice(row)
                        is Row.FontSize -> bindFontSize()
                        is Row.Link -> bindLink(row)
                    }
                )
                shown++
            }
        }
        emptyView.visibility = if (shown == 0) View.VISIBLE else View.GONE
    }

    /** شريط الأقسام الأفقي (الكل · المحرر · ...): نفس مظهر الـ segmented control للحالة المختارة. */
    private fun renderCategories() {
        categoriesBar.removeAllViews()
        val labels = listOf(getString(R.string.settings_all_categories)) + groups.map { getString(it.section.title) }
        labels.forEachIndexed { i, label ->
            val selected = (i - 1) == selectedCategory
            val chip = TextView(this).apply {
                text = label
                gravity = Gravity.CENTER
                textSize = 12.5f
                setPadding(dp(14), 0, dp(14), 0)
                setBackgroundResource(if (selected) R.drawable.bg_pg_segment_selected else R.drawable.bg_pg_segment_unselected)
                setTextColor(
                    ContextCompat.getColor(
                        this@SettingsActivity,
                        if (selected) R.color.rin_pg_on_accent_fill else R.color.rin_pg_segment_text
                    )
                )
                setTypeface(typeface, if (selected) android.graphics.Typeface.BOLD else android.graphics.Typeface.NORMAL)
                setOnClickListener {
                    selectedCategory = i - 1
                    if (query.isNotEmpty()) searchField.setText("") else render()
                }
            }
            val lp = LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, dp(36))
            if (i > 0) lp.marginStart = dp(6)
            categoriesBar.addView(chip, lp)
        }
    }

    /** النص القابل للبحث لكل صف: العنوان + الشرح + خيارات الاختيار. */
    private fun searchText(row: Row): String = when (row) {
        is Row.Section -> getString(row.title)
        is Row.Toggle -> getString(row.title) + " " + getString(row.hint)
        is Row.Choice -> getString(row.title) + " " + (row.hint?.let { getString(it) } ?: "") + " " +
            row.options.joinToString(" ") { it.labelText ?: getString(it.labelRes) }
        is Row.FontSize -> getString(R.string.settings_font_size_label, AppSettings.getEditorFontSizeSp(this))
        is Row.Link -> getString(row.title) + " " + getString(row.hint)
    }

    private fun inflateRow(layout: Int): View = layoutInflater.inflate(layout, container, false)

    private fun bindSection(row: Row.Section): View =
        (inflateRow(R.layout.item_setting_section) as TextView).apply { setText(row.title) }

    private fun bindToggle(row: Row.Toggle): View {
        val view = inflateRow(R.layout.item_setting_switch)
        view.findViewById<TextView>(R.id.settingTitle).setText(row.title)
        view.findViewById<TextView>(R.id.settingHint).setText(row.hint)
        val toggle = view.findViewById<Switch>(R.id.settingSwitch)
        toggle.isChecked = AppSettings.getBoolean(this, row.key)
        // الصف كله قابل للنقر (هدف لمس أكبر)؛ المفتاح نفسه غير قابل للنقر مباشرة.
        view.setOnClickListener {
            toggle.toggle()
            AppSettings.setBoolean(this, row.key, toggle.isChecked)
        }
        return view
    }

    private fun bindChoice(row: Row.Choice): View {
        val view = inflateRow(R.layout.item_setting_choice)
        view.findViewById<TextView>(R.id.settingTitle).setText(row.title)
        val hint = view.findViewById<TextView>(R.id.settingHint)
        if (row.hint != null) hint.setText(row.hint) else hint.visibility = View.GONE

        val optionsBar = view.findViewById<LinearLayout>(R.id.settingOptions)
        // Segmented control: كل خيار TextView بخلفية/لون نص/سماكة تتبدّل بين bg_segment_selected
        // (بنفسجي ممتلئ + نص أبيض عريض) وbg_segment_unselected (رمادي محايد + نص خافت) بدل
        // إبقاء لون/سماكة النص ثابتين وتبديل الخلفية بس — كانت الحالة المختارة قبل هيك ما
        // تبيّن بوضوح كافي.
        val buttons = row.options.map { option ->
            TextView(this).apply {
                text = option.labelText ?: getString(option.labelRes)
                gravity = Gravity.CENTER
                textSize = 12.5f
            }
        }
        fun refresh() {
            val current = row.read()
            buttons.forEachIndexed { index, button ->
                val selected = row.options[index].value == current
                button.setBackgroundResource(if (selected) R.drawable.bg_pg_segment_selected else R.drawable.bg_pg_segment_unselected)
                button.setTextColor(
                    ContextCompat.getColor(
                        this@SettingsActivity,
                        if (selected) R.color.rin_pg_on_accent_fill else R.color.rin_pg_segment_text
                    )
                )
                button.setTypeface(button.typeface, if (selected) android.graphics.Typeface.BOLD else android.graphics.Typeface.NORMAL)
            }
        }
        buttons.forEachIndexed { index, button ->
            val params = LinearLayout.LayoutParams(0, dp(40), 1f)
            if (index > 0) params.marginStart = dp(4)
            optionsBar.addView(button, params)
            button.setOnClickListener {
                row.write(row.options[index].value)
                refresh()
                row.onChanged?.invoke()
            }
        }
        refresh()
        return view
    }

    private fun bindFontSize(): View {
        val view = inflateRow(R.layout.item_setting_slider)
        val title = view.findViewById<TextView>(R.id.settingTitle)
        val seek = view.findViewById<SeekBar>(R.id.settingSeek)
        val min = AppSettings.MIN_FONT_SIZE_SP
        val current = AppSettings.getEditorFontSizeSp(this)
        seek.max = (AppSettings.MAX_FONT_SIZE_SP - min).toInt()
        seek.progress = (current - min).toInt()
        title.text = getString(R.string.settings_font_size_label, current)
        seek.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(bar: SeekBar?, progress: Int, fromUser: Boolean) {
                val sp = min + progress
                title.text = getString(R.string.settings_font_size_label, sp)
                if (fromUser) AppSettings.setEditorFontSizeSp(this@SettingsActivity, sp)
            }
            override fun onStartTrackingTouch(bar: SeekBar?) {}
            override fun onStopTrackingTouch(bar: SeekBar?) {}
        })
        return view
    }

    private fun bindLink(row: Row.Link): View {
        val view = inflateRow(R.layout.item_setting_link)
        RsIcons.only(view.findViewById<TextView>(R.id.settingIcon), row.icon, 24, androidx.core.content.ContextCompat.getColor(this, R.color.rin_pg_accent))
        view.findViewById<TextView>(R.id.settingTitle).setText(row.title)
        view.findViewById<TextView>(R.id.settingHint).setText(row.hint)
        view.setOnClickListener { row.onClick() }
        return view
    }

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).roundToInt()
}
