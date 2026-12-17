package com.dlof.rinlang

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.text.Editable
import android.text.InputFilter
import android.text.InputType
import android.text.Spanned
import android.text.SpannableStringBuilder
import android.text.TextPaint
import android.view.KeyEvent
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager
import android.text.TextUtils
import android.util.AttributeSet
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.VideoView
import android.widget.MediaController
import android.webkit.WebView
import android.webkit.WebViewClient
import android.net.Uri
import org.json.JSONObject
import kotlin.math.max
import kotlin.math.roundToInt
import kotlin.math.min

/**
 * Draws a Indsintime Fabric tree (the JSON [RinEngine.renderView] / [RinEngine.IndsinSession] return —
 * see `indsin::fabricToJsonString` on the native side) directly onto a [Canvas]. This is the real
 * pixel-accurate preview surface: every rectangle/text run drawn here comes straight from the
 * geometry & resolved attributes the native Indsin layout engine computed, not a simulation.
 *
 * Coordinate space: the Fabric's x/y/w/h are in the same "root px" space [RinEngine.renderView]
 * was asked to lay out at (see [rootWidthPx]). This view maps that space onto itself at [zoom],
 * with 1 root-px == 1dp at zoom = 1 so a 390-wide Fabric roughly fills a 390dp-wide phone.
 */
class IndsinFabricView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : FrameLayout(context, attrs) {

    /** Node kinds, mirroring `indsin::StrandKind` (rin_indsin_strand.h) exactly. */
    private object Kind {
        const val TEXT = "Text"; const val IMAGE = "Image"; const val BUTTON = "Button"
        const val CARD = "Card"; const val COLUMN = "Column"; const val ROW = "Row"
        const val STACK = "Stack"; const val DIVIDER = "Divider"
        // New: app chrome, media, and table — mirror the StrandKind additions noted in
        // rin_indsin_layout.h (HEADER/TOPBAR/BOTTOMBAR/DRAWER/MENU/MENUITEM/TABLE/TABLEROW/
        // VIDEO/AUDIO/WEBVIEW/SCAFFOLD/SPLASH). Video remains a Canvas thumbnail for local files,
        // while `video_url=` gets a real remote playback overlay supplied by the host view.
        // The source language stays provider-neutral.
        const val HEADER = "Header"; const val TOPBAR = "TopBar"; const val BOTTOMBAR = "BottomBar"
        const val DRAWER = "Drawer"; const val MENU = "Menu"; const val MENUITEM = "MenuItem"
        const val TABLE = "Table"; const val TABLEROW = "TableRow"
        const val VIDEO = "Video"; const val AUDIO = "Audio"; const val WEBVIEW = "WebView"
        const val SCAFFOLD = "Scaffold"; const val SPLASH = "Splash"
        const val BANNER = "Banner"
        // Overlay Engine (rin_indsin_overlay.h / rin_indsin_paint.h's colorForKind): Dialog paints
        // like a Card (theme surface role); Tooltip paints like a small neutral chip.
        const val DIALOG = "Dialog"; const val TOOLTIP = "Tooltip"
        // Missing-components pass (rin_indsin_layout.h): Badge is a small self-drawn pill+label,
        // never a plain box. Spacer is a pure layout strand -- an invisible flexible gap -- and
        // must draw nothing at all, same as the native Dye backend (rin_indsin_paint.h) treats it.
        const val BADGE = "Badge"; const val SPACER = "Spacer"
        // §21: Object Inspector (rin_indsin_object.h) — a live, read-only card synthesized from a
        // registered `.object("id") ... container.(); .end/object` value. Native already lowers
        // it to a Card-like Box with plain Text children (title + "key: value" rows) via
        // applyObjectConveniences(), so no bespoke drawing beyond the background box below is
        // needed — the Text children draw themselves through the ordinary recursive walk.
        const val OBJECT = "Object"

        // ---- Live preview closes the parity gap: these kinds already exist natively
        // (indsin::StrandKind, rin_indsin_paint.h) — the "missing components" pass and the
        // ready-elements expansion — but previously had no case below, so they fell into the
        // generic else-branch as a plain, undecorated box: a Checkbox drew as an empty square
        // with no tick, a Progress bar never showed its fill, an Input never showed its
        // placeholder. Every one of these now gets the same content a real render would show.
        const val PROGRESS = "Progress"; const val CHECKBOX = "Checkbox"; const val SWITCH = "Switch"
        const val AVATAR = "Avatar"; const val INPUT = "Input"; const val TEXTAREA = "TextArea"
        const val TABS = "Tabs"; const val TABITEM = "TabItem"
        const val ICON = "Icon"; const val ICONBUTTON = "IconButton"
        // Ready-elements expansion (docs/RIN_ELEMENTS.md):
        const val LINK = "Link"; const val RADIO = "Radio"; const val SLIDER = "Slider"
        const val SEARCH = "Search"; const val SELECT = "Select"; const val FILE = "File"
        const val DATE = "Date"; const val TIME = "Time"; const val CODE_EDITOR = "CodeEditor"
        const val CALCULATOR = "Calculator"; const val LIST = "List"; const val LISTITEM = "ListItem"
        // Sidebar/Popup never appear here: they're pure tag aliases the native side already
        // resolves onto Drawer/Dialog (see strandKindFromTag() in rin_indsin_strand.h), so the
        // Fabric JSON this view reads always says "kind":"Drawer"/"Dialog" already.

        // UI/UX Library Expansion (rin_indsin_strand.h's StrandKind enum, rin_indsin_paint.h):
        // Tag/Breadcrumb/Pagination are pure Row-shaped containers of real synthesized Text/Button
        // children (see rin_indsin_components_ext.h) -- same "children draw themselves" relationship
        // Tabs/List already have below, so only Tag needs its own case (for the pill background;
        // its children still recurse normally). Kbd/Rating/Skeleton/Steps/StepItem/Timeline/
        // TimelineItem/Spinner/DonutChart are attribute-driven leaves that previously had no case
        // here at all (same gap Badge/Spacer/Progress had before the passes above closed it), so
        // they fell into the generic else-branch as a plain undecorated box.
        const val TAG = "Tag"; const val KBD = "Kbd"; const val RATING = "Rating"
        const val SKELETON = "Skeleton"; const val SPINNER = "Spinner"
        const val STEPS = "Steps"; const val STEPITEM = "StepItem"
        const val TIMELINE = "Timeline"; const val TIMELINEITEM = "TimelineItem"
        const val BREADCRUMB = "Breadcrumb"; const val PAGINATION = "Pagination"
        const val DONUT_CHART = "DonutChart"
        // Pro charts (rin_indsin_paint.h paintSparkline/paintBarChart/paintProgressRing): attribute-driven leaves.
        const val SPARKLINE = "Sparkline"; const val BAR_CHART = "BarChart"; const val PROGRESS_RING = "ProgressRing"
        // Collapsible lists (rin_indsin_collapsible.h): structural containers whose Row/Column/Text
        // children are synthesized natively, so they draw like plain Columns (transparent, border only
        // when the source asked for one) and their children draw themselves.
        const val ACCORDION = "Accordion"; const val ACCORDION_ITEM = "AccordionItem"
        const val EXPANDABLE_LIST = "ExpandableList"; const val TREE_VIEW = "TreeView"
        const val TREE_NODE = "TreeNode"; const val NESTED_LIST = "NestedList"; const val NESTED_ITEM = "NestedItem"
        val COLLAPSIBLE = setOf(ACCORDION, ACCORDION_ITEM, EXPANDABLE_LIST, TREE_VIEW, TREE_NODE, NESTED_LIST, NESTED_ITEM)
    }

    private val defaultBar = Color.rgb(30, 31, 40)
    private val defaultDrawer = Color.rgb(22, 23, 30)
    private val defaultMedia = Color.rgb(18, 18, 26)
    private val defaultTableLine = Color.argb(60, 255, 255, 255)
    private val defaultTableHeaderBg = Color.rgb(34, 36, 48)

    // ---- default palette — must match indsin::colorForKind() in rin_indsin_paint.h exactly ----
    private val defaultCard = Color.rgb(40, 42, 54)
    private val defaultButton = Color.rgb(124, 92, 255)
    private val defaultText = Color.rgb(230, 230, 240)
    private val defaultImage = Color.rgb(70, 70, 90)
    private val defaultDivider = Color.rgb(51, 51, 63)
    private val defaultContainer = Color.rgb(24, 25, 32) // Column/Row/Stack/Custom root fallback
    private val defaultBanner = Color.rgb(44, 47, 61) // neutral Banner default; see bannerTypeColor()
    private val defaultDialog = Color.rgb(40, 42, 54) // matches indsin::colorForKind()'s Theme::surface for DIALOG
    private val defaultTooltip = Color.rgb(60, 62, 74) // matches Theme::neutral for TOOLTIP
    private val scrimColor = Color.argb(140, 0, 0, 0)

    // Remote media overlays: the Canvas renderer remains the design-time fallback, while
    // `video_url=` gets a real playback surface on top of the matching Fabric rectangle.
    private val remoteMediaViews = linkedMapOf<String, View>()

    /**
     * Embedded HTML assistance for the single official Indsin preview. C++ remains authoritative
     * for Rin execution, layout and hit-testing; WebView is only a rendering capability for things
     * Android Canvas/Indsin should not reimplement (HTML/CSS, remote pages, rich web content).
     * It is an overlay inside this same IndsinFabricView, never a second preview.
     */
    private val htmlAssistViews = linkedMapOf<String, WebView>()
    private var lastHtmlAssistSignature = ""
    private var lastRemoteMediaSignature = ""
    private val mainHandler = android.os.Handler(android.os.Looper.getMainLooper())
    private val remoteFontCache = mutableMapOf<String, android.graphics.Typeface>()
    private val pendingFontUrls = mutableSetOf<String>()
    // Remote images: `src="https://..."` (Image/Avatar/etc.) downloads once into app cache and
    // decodes from disk from then on — same "download once, cache, reuse offline" shape as
    // remoteFontCache/pendingFontUrls above, just keyed by the target box size too (a small
    // Avatar and a large Image sharing one URL still want independently-downsampled bitmaps).
    private val pendingImageUrls = mutableSetOf<String>()
 // ~55% black — matches indsin::scrimColor()'s RGB, opacity is this renderer's own convention (see rin_indsin_paint.h's SCRIM_RECT comment)

    // ---- live-preview additions: field boxes (Input/TextArea/Search/Select/File/Date/Time/
    // CodeEditor all share the same bordered look natively — see paintField in rin_indsin_paint.h)
    // and the small controls (Checkbox/Switch/Progress/Radio/Slider/Avatar/Icon). ----
    private val defaultFieldBg = Color.rgb(30, 31, 40) // Theme::surface, slightly darker than Card
    private val defaultFieldBorder = Color.argb(120, 255, 255, 255)
    private val defaultPlaceholder = Color.argb(140, 230, 230, 240) // dimmer than defaultText
    private val defaultTrack = Color.rgb(51, 51, 63) // unfilled Progress/Slider track — matches defaultDivider
    private val defaultLink = Color.rgb(95, 211, 255) // link-toned text — matches toneColor("info")
    private val defaultVisitedLink = Color.rgb(160, 130, 255) // Link `visited="true"` — a muted
        // violet, distinct from both the unvisited link tone and defaultButton's brighter purple

    // ---- must match indsin::bannerTypeColor() in rin_indsin_paint.h exactly ----
    private fun bannerTypeColor(type: String): Int = when (type) {
        "success" -> Color.rgb(46, 160, 67)
        "warning" -> Color.rgb(212, 167, 44)
        "error" -> Color.rgb(209, 69, 69)
        "action" -> Color.rgb(124, 92, 255)
        "progress", "info" -> Color.rgb(58, 110, 196)
        else -> defaultBanner
    }

    // ---- tone= semantic role -> color, same roles rin_indsin_paint.h's resolveColor() resolves
    // against the active Theme (falls back to this project's own @theme=Professional values when
    // no theme lookup is wired up on this side yet, so Badge/Button tone= isn't just ignored). ----
    private fun toneColor(tone: String): Int = when (tone) {
        "primary" -> defaultButton // #7C5CFF
        "secondary" -> Color.rgb(0x22, 0xC8, 0x8E)
        "success" -> Color.rgb(0x22, 0xC8, 0x8E)
        "danger" -> Color.rgb(0xF1, 0x4C, 0x4C)
        "warning" -> Color.rgb(0xE8, 0xB2, 0x3D)
        "info" -> Color.rgb(0x5F, 0xD3, 0xFF)
        "neutral" -> Color.rgb(0x91, 0x98, 0xA3)
        else -> defaultButton
    }

    var rootWidthPx: Int = 390
    var rootHeightPx: Int = 640
        private set

    var zoom: Float = 1f
        set(value) {
            field = value.coerceIn(0.25f, 3f)
            onZoomChanged?.invoke(field)
            requestLayout()
            invalidate()
        }

    /** Fired whenever [zoom] changes (toolbar +/- buttons or, in future, a pinch gesture on the canvas). */
    var onZoomChanged: ((zoom: Float) -> Unit)? = null

    var showGrid: Boolean = false
        set(value) { field = value; invalidate() }

    var showSafeArea: Boolean = false
        set(value) { field = value; invalidate() }

    /** يرسم حدود كل عنصر (أداة تخطيط): يكشف الحشو والهوامش والعناصر المتجاوزة بلا فتح المفتّش. */
    var showBounds: Boolean = false
        set(value) { field = value; invalidate() }

    /** رسم تخطيطي للهيكل: كل مستوى تداخل بلون، بهندسة المحرك الدقيقة (يحلّ محل رسم المحتوى). */
    var showLayers: Boolean = false
        set(value) { field = value; invalidate() }
    private val layerFill = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val layerStroke = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE; strokeWidth = 1.2f }
    private val layerText = TextPaint(Paint.ANTI_ALIAS_FLAG).apply { textSize = 8.5f; typeface = android.graphics.Typeface.MONOSPACE }
    private val layerColors = intArrayOf(0xFF6C5CE7.toInt(), 0xFF00B8D9.toInt(), 0xFF36B37E.toInt(), 0xFFFFAB00.toInt(),
        0xFFFF5630.toInt(), 0xFFEC407A.toInt(), 0xFF8E24AA.toInt(), 0xFF26A69A.toInt())

    /** وضع التحديد: اللمسة تحدّد العنصر وتبلّغ [onSelect] (للانتقال إلى سطره) بدل تنفيذ onTap في الجلسة. */
    var selectMode: Boolean = false
        set(value) { field = value; if (!value) { selectedNode = null; invalidate() } }
    var onSelect: ((node: JSONObject?) -> Unit)? = null
    private var selectedNode: JSONObject? = null
    private val boundsPaint = Paint().apply { style = Paint.Style.STROKE; strokeWidth = 1f; color = Color.argb(110, 255, 64, 129) }

    /** The Fabric root node (the object under the top-level `"fabric"` key), or null while empty/erroring. */
    private var fabric: JSONObject? = null

    // ---- Overlay Engine (rin_indsin_overlay.h) ----
    //
    // The top-level result JSON's `"overlays"` array (see overlayLayerJson() in rin_indsin_c_api.cpp).
    // Each entry's `box`/`scrimRect` are already the corrected, viewport-relative coordinates
    // (buildOverlayLayer() on the native side mutated the Strand's own x/y in place, so the
    // Fabric tree walked by [drawNode] already has them too) — what this array adds is what a
    // single node's generic {kind,x,y,w,h,attrs} shape can't carry: *which* nodes are overlays
    // (so the normal recursive walk skips them and their descendants), their back-to-front
    // stacking order, and their scrim/modal metadata.
    private var overlayEntries: List<JSONObject> = emptyList()
    /** Screen (canvas) background from the engine; null = old engine/no info -> containers fill as before. */
    private var canvasColor: Int? = null
    /** Canvas gradient end color + CSS angle (engine "canvas".background2/angle); null = solid canvas. */
    private var canvasColor2: Int? = null
    /** All canvas gradient stops (2..16, equally spaced) when the engine sends "stops"; overrides [canvasColor2]. */
    private var canvasStops: IntArray? = null
    private var canvasAngle: Float = 180f

    /** Linear gradient across [rect] along a CSS angle (180 = top->bottom, 90 = left->right) — same math as the native rasterizer. */
    private fun gradientShader(rect: RectF, c1: Int, c2: Int, angleDeg: Float, stops: IntArray? = null): LinearGradient {
        val th = Math.toRadians(angleDeg.toDouble())
        val dx = Math.sin(th).toFloat(); val dy = (-Math.cos(th)).toFloat()
        val half = (Math.abs(rect.width() * dx) + Math.abs(rect.height() * dy)) / 2f
        val cx = rect.centerX(); val cy = rect.centerY()
        if (stops != null && stops.size >= 2)
            return LinearGradient(cx - dx * half, cy - dy * half, cx + dx * half, cy + dy * half, stops, null, Shader.TileMode.CLAMP)
        return LinearGradient(cx - dx * half, cy - dy * half, cx + dx * half, cy + dy * half, c1, c2, Shader.TileMode.CLAMP)
    }
    private var overlayNames: Set<String> = emptySet()

    /** Fired with root-px coordinates on a single tap — forwarded straight to [IndsinPreviewManager.tap]. */
    var onTap: ((x: Double, y: Double) -> Unit)? = null

    /** Fired on long-press with the deepest Fabric node under the finger (or null if none) — Inspector. */
    var onInspect: ((node: JSONObject?) -> Unit)? = null

    /**
     * Events (spec §events): fired with root-px coordinates whenever the gesture detector below
     * recognizes the matching gesture — forwarded straight to [IndsinPreviewManager.longPress]/
     * [doubleTap]/[hover]. These fire ALONGSIDE [onInspect] on a long-press (Inspector is a dev
     * tool, unrelated to whether the tapped Strand happens to also declare `onLongPress=`) —
     * both simply run off the same GestureDetector callback.
     */
    var onLongPressHandler: ((x: Double, y: Double) -> Unit)? = null
    var onDoubleTapHandler: ((x: Double, y: Double) -> Unit)? = null

    /** [entering] true = pointer just entered the Strand named [strandName], false = it just left
     * (a plain hit-test can't tell "which Strand" apart from "which pixel", so this view resolves
     * that itself in [onHoverEvent] below before forwarding — see [lastHoveredName]). */
    var onHoverHandler: ((x: Double, y: Double, entering: Boolean) -> Unit)? = null

    /**
     * New: page navigation, e.g. going from `main.rin` to `mu.rin`.
     * Fired with the target filename whenever:
     *  (a) the tapped node (or an ancestor) has an attr `onTap="navigate:mu.rin"`, or
     *  (b) [duration] ms elapse after [setFabric] on a page whose root has `navigate="mu.rin"`
     *      (a splash/loading screen that auto-advances — see `duration=`).
     * The actual file switch (loading/parsing/rendering "mu.rin") is the host app's job; this
     * view only detects *when* to navigate and *where* to.
     */
    var onNavigate: ((target: String) -> Unit)? = null

    /**
     * Link concepts (docs/link.md): fired with an absolute URL whenever a tapped node resolves
     * to an *external* link — either `onTap="open:https://..."` or a bare `href=` attribute
     * (Link's shorthand for onTap) whose value carries a URL scheme. Internal targets (a bare
     * filename/route, or one starting with "/") go through [onNavigate] instead, exactly like
     * `onTap="navigate:..."` already does — `href` is just sugar over that same split, so a
     * `Link` never needs an explicit `onTap` for either case.
     */
    var onOpenUrl: ((url: String) -> Unit)? = null

    private val navHandler = android.os.Handler(android.os.Looper.getMainLooper())
    private var pendingAutoNavigate: Runnable? = null
    /** «الهدف|المدة» للمؤقت المضبوط حالياً: يمنع إعادة ضبطه مع كل إطار (انظر setFabric). */
    private var armedNavKey: String? = null

    /** True for `href`/`onTap="open:..."` values that name an external resource rather than an
     * in-app route — a URL scheme (`http:`, `https:`, `mailto:`, `tel:`) present. A bare filename
     * like "mu.rin" or a path like "/settings" is never external. */
    private fun isExternalTarget(target: String): Boolean =
        Regex("^(https?|mailto|tel):", RegexOption.IGNORE_CASE).containsMatchIn(target)

    /** Walks up from the hit node to find the nearest `onTap="navigate:...."` instruction, or a
     * bare `href=` attribute (Link's shorthand — see [onOpenUrl]) that resolves to an internal
     * route rather than an external URL. */
    private fun navigateTargetForTap(node: JSONObject?): String? {
        val attrs = node?.optJSONObject("attrs") ?: return null
        val onTap = attrs.optString("onTap")
        if (onTap.startsWith("navigate:")) return onTap.removePrefix("navigate:").trim()
        val href = attrs.optString("href").trim()
        if (href.isNotEmpty() && onTap.isEmpty() && !isExternalTarget(href)) return href
        return null
    }

    /** Mirror of [navigateTargetForTap] for the external-URL half of the same shorthand: an
     * `onTap="open:URL"` instruction, or a bare `href=` that carries a URL scheme. */
    private fun openUrlTargetForTap(node: JSONObject?): String? {
        val attrs = node?.optJSONObject("attrs") ?: return null
        val onTap = attrs.optString("onTap")
        if (onTap.startsWith("open:")) return onTap.removePrefix("open:").trim()
        val href = attrs.optString("href").trim()
        if (href.isNotEmpty() && onTap.isEmpty() && isExternalTarget(href)) return href
        return null
    }

    /*
     * Fabric coordinates are logical Indsin units (the same dp-like unit used by the native
     * layout engine). The old renderer multiplied them by Android density, which made a
     * 390-wide design become ~1000px on a phone and then forced it into an EXACTLY-sized
     * ScrollView child. The result was clipping/stretch-like visual corruption.
     *
     * The live preview is a design canvas, not a native dp surface: at zoom=1 the complete
     * logical device width is fitted to the actual preview viewport. Zoom is then applied on
     * top of that single scale. All drawing, hit testing and media overlays use this exact
     * same transform.
     */
    private fun previewScale(): Float {
        val rw = rootWidthPx.coerceAtLeast(1).toFloat()
        val viewportW = width.toFloat().coerceAtLeast(1f)
        return (viewportW / rw) * zoom
    }

    private val fillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
    private val strokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 1.2f
    }
    private val textPaint = TextPaint(Paint.ANTI_ALIAS_FLAG)
    private val gridPaint = Paint().apply { color = Color.argb(28, 255, 255, 255); strokeWidth = 1f }
    private val safeAreaPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 1.5f
        color = Color.argb(140, 124, 92, 255)
        pathEffect = android.graphics.DashPathEffect(floatArrayOf(8f, 6f), 0f)
    }
    private val inspectHighlightPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 2.5f
        color = Color.rgb(255, 196, 77)
    }
    private val bitmapPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { isFilterBitmap = true }

    // ---- real image loading: `<Image src="...">` now decodes an actual file instead of only
    // ever drawing the placeholder glyph. `src` resolves relative to the *same* project root
    // save/installation/file already write to (RinEngine.currentBaseDir()) — so an image a Rin
    // program just saved or that was imported into the project shows up for real here. Absolute
    // paths and file:// URIs work too. Falls back to the old placeholder when nothing decodable
    // is found, so unresolved/mistyped src= still reads clearly as "image, not yet there" rather
    // than a blank box or a crash. ----
    private val bitmapCache = object : android.util.LruCache<String, android.graphics.Bitmap>(24) {
        override fun entryRemoved(evicted: Boolean, key: String, oldValue: android.graphics.Bitmap, newValue: android.graphics.Bitmap?) {
            if (evicted && oldValue !== newValue) oldValue.recycle()
        }
    }
    private val missingSrc = HashSet<String>()

    // ---- real video thumbnails: `<Video src="...">` now decodes an actual frame from the file
    // instead of only ever drawing the placeholder glyph — same upgrade [loadBitmapForRect]
    // already gave Image, just via MediaMetadataRetriever since the source is a video container,
    // not a still image. Kept as a separate cache from images: different decode path/cost, and a
    // video src should never collide with an unrelated image cached under the same string. ----
    private val videoThumbCache = object : android.util.LruCache<String, android.graphics.Bitmap>(8) {
        override fun entryRemoved(evicted: Boolean, key: String, oldValue: android.graphics.Bitmap, newValue: android.graphics.Bitmap?) {
            if (evicted && oldValue !== newValue) oldValue.recycle()
        }
    }
    private val missingVideoSrc = HashSet<String>()

    /** Node currently highlighted by the Inspector (long-press), drawn on top after the tree. */
    private var inspectedNode: JSONObject? = null

    init {
        // FrameLayout is a ViewGroup: Android skips onDraw() entirely for a ViewGroup unless
        // willNotDraw is false (or a background is set). The XML layouts happened to set
        // android:background, but views created in code (e.g. PackageDetailActivity's live preview)
        // had none, so the Fabric was never painted -> blank preview.
        setWillNotDraw(false)
        // setShadowLayer() (used for Card `shadow=` attrs) requires a software layer.
        setLayerType(LAYER_TYPE_SOFTWARE, null)
    }

    /** A software layer allocates a full-size bitmap; a tall page at high zoom can exceed the
     * canvas bitmap limit ("trying to draw too large bitmap") and crash or draw nothing. Above the
     * budget we fall back to the normal hardware path (shadows degrade, content still shows). */
    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        val wanted = if (w.toLong() * h.toLong() * 4L > 48L * 1024L * 1024L) LAYER_TYPE_NONE else LAYER_TYPE_SOFTWARE
        if (layerType != wanted) setLayerType(wanted, null)
    }

    private val gestureDetector = GestureDetector(context, object : GestureDetector.SimpleOnGestureListener() {
        override fun onSingleTapUp(e: MotionEvent): Boolean {
            val (rx, ry) = viewToRoot(e.x, e.y)
            if (selectMode) {
                val pick = fabric?.let { hitTest(it, rx.toFloat(), ry.toFloat()) }
                selectedNode = pick; inspectedNode = pick
                onSelect?.invoke(pick); invalidate()
                return true
            }
            onTap?.invoke(rx, ry)
            val hit = fabric?.let { hitTest(it, rx.toFloat(), ry.toFloat()) }
            navigateTargetForTap(hit)?.let { onNavigate?.invoke(it) }
            openUrlTargetForTap(hit)?.let { onOpenUrl?.invoke(it) }
            return true
        }

        override fun onLongPress(e: MotionEvent) {
            val (rx, ry) = viewToRoot(e.x, e.y)
            val hit = fabric?.let { hitTest(it, rx.toFloat(), ry.toFloat()) }
            inspectedNode = hit
            onInspect?.invoke(hit)
            onLongPressHandler?.invoke(rx, ry) // separate from the Inspector above -- see its own doc comment
            invalidate()
        }

        override fun onDoubleTap(e: MotionEvent): Boolean {
            val (rx, ry) = viewToRoot(e.x, e.y)
            onDoubleTapHandler?.invoke(rx, ry)
            return true
        }
    })

    override fun onTouchEvent(event: MotionEvent): Boolean {
        gestureDetector.onTouchEvent(event)
        return true
    }

    // ---- Hover (mouse/stylus/trackpad hosts -- see rin_indsin_needle.h's dispatchHover doc
    // comment): Android delivers ACTION_HOVER_ENTER/MOVE/EXIT to onHoverEvent for a pointer that
    // is NOT touching the screen (a real mouse, or a stylus in "hover" range). There is no native
    // per-Strand hover *state* kept here -- this view only remembers which Strand's *name* it last
    // considered hovered, fires onHoverHandler(..., false) on it the moment the pointer moves onto
    // a DIFFERENT Strand (or leaves the view entirely), then onHoverHandler(..., true) on whatever
    // is under the pointer now -- a plain enter/exit pair, same as any native UI toolkit's hover. ----
    private var lastHoveredName: String? = null

    override fun onHoverEvent(event: MotionEvent): Boolean {
        when (event.action) {
            android.view.MotionEvent.ACTION_HOVER_MOVE, android.view.MotionEvent.ACTION_HOVER_ENTER -> {
                val (rx, ry) = viewToRoot(event.x, event.y)
                val hit = fabric?.let { hitTest(it, rx.toFloat(), ry.toFloat()) }
                val hitName = hit?.optString("name")?.takeIf { it.isNotEmpty() }
                if (hitName != lastHoveredName) {
                    lastHoveredName = hitName
                    onHoverHandler?.invoke(rx, ry, true) // native side re-hit-tests at (rx,ry) itself
                }
            }
            android.view.MotionEvent.ACTION_HOVER_EXIT -> {
                if (lastHoveredName != null) {
                    val (rx, ry) = viewToRoot(event.x, event.y)
                    onHoverHandler?.invoke(rx, ry, false)
                    lastHoveredName = null
                }
            }
        }
        return super.onHoverEvent(event)
    }

    private fun viewToRoot(vx: Float, vy: Float): Pair<Double, Double> {
        val scale = previewScale().coerceAtLeast(0.0001f)
        return (vx / scale).toDouble() to (vy / scale).toDouble()
    }

    /** Clears the Inspector highlight (call when the info panel is dismissed). */
    fun clearInspection() {
        inspectedNode = null
        // تنقّل/إعادة تشغيل صفحة: اسمح لمؤقت الانتقال التلقائي بأن يُضبط من جديد حتى لو بقي الهدف نفسه.
        pendingAutoNavigate?.let { navHandler.removeCallbacks(it) }
        pendingAutoNavigate = null
        armedNavKey = null
        invalidate()
    }

    /**
     * Replaces the drawn Fabric with [node] (pass null to show an empty canvas — e.g. while the
     * very first render is pending). [rootW]/[rootH] size the view's intrinsic content bounds.
     * [overlays] is the result JSON's top-level `"overlays"` array (see the Overlay Engine note
     * above) — omit it (or pass null) for a caller that hasn't been updated for the Overlay
     * Engine yet; every open Dialog/anchored Tooltip then simply draws inline at whatever
     * position the Fabric tree gives it, exactly as before this feature existed.
     */
    fun setFabric(node: JSONObject?, rootW: Int, rootH: Int, overlays: org.json.JSONArray? = null, canvasInfo: JSONObject? = null) {
        node?.let { try { foldResolved(it) } catch (_: Throwable) { } }
        fabric = node
        trackEditRect(node)
        // Design canvas (engine envelope "canvas": {width,height,background,source}): the screen background
        // behind the Fabric — the root's `<Screen bg>`, else the host default, else the theme background.
        canvasColor = canvasInfo?.optString("background")?.takeIf { it.length == 7 && it[0] == '#' }
            ?.let { try { Color.parseColor(it) } catch (_: Throwable) { null } }
        canvasColor2 = canvasInfo?.optString("background2")?.takeIf { it.length == 7 && it[0] == '#' }
            ?.let { try { Color.parseColor(it) } catch (_: Throwable) { null } }
        canvasAngle = canvasInfo?.optDouble("angle", 180.0)?.toFloat() ?: 180f
        canvasStops = canvasInfo?.optJSONArray("stops")?.let { arr ->
            val out = (0 until arr.length()).mapNotNull { i -> try { Color.parseColor(arr.optString(i)) } catch (_: Throwable) { null } }
            if (out.size >= 2) out.toIntArray() else null
        }
        rootWidthPx = max(1, rootW)
        rootHeightPx = max(1, rootH)

        overlayEntries = (0 until (overlays?.length() ?: 0)).mapNotNull { overlays?.optJSONObject(it) }
        overlayNames = overlayEntries.mapNotNull { it.optString("name").takeIf(String::isNotEmpty) }.toSet()

        // New: splash/loading pages — root attrs `duration="2000" navigate="mu.rin"` mean "auto
        // advance to mu.rin after 2000ms". Re-armed on every setFabric so switching pages cancels
        // whatever timer belonged to the previous page.
        val rootAttrs = node?.optJSONObject("attrs")
        val navigateTarget = rootAttrs?.optString("navigate")?.takeIf { it.isNotBlank() }
        val durationMs = rootAttrs?.optString("duration")?.toLongOrNull()
        val navKey = if (navigateTarget != null && durationMs != null && durationMs >= 0) "$navigateTarget|$durationMs" else null
        // كل إطار (ضغطة مفتاح، لمسة، tick للتأثيرات كل ~16ms) يمرّ من هنا: إعادة ضبط المؤقت دائماً كانت تؤجّل
        // الانتقال التلقائي إلى ما لا نهاية مع أي حركة أو تعديل. نُعيد الضبط فقط إن تغيّر الهدف/المدة أو انتهت الصفحة.
        if (navKey != armedNavKey) {
            pendingAutoNavigate?.let { navHandler.removeCallbacks(it) }
            pendingAutoNavigate = null
            armedNavKey = navKey
            if (navKey != null && navigateTarget != null && durationMs != null) {
                val r = Runnable { armedNavKey = null; pendingAutoNavigate = null; onNavigate?.invoke(navigateTarget) }
                pendingAutoNavigate = r
                navHandler.postDelayed(r, durationMs)
            }
        }

        requestLayout()
        try { syncRemoteMediaOverlays(node) } catch (t: Throwable) {
            android.util.Log.e("IndsinFabricView", "remote media overlay failed", t)
        }
        try { syncHtmlAssistOverlays(node) } catch (t: Throwable) {
            android.util.Log.e("IndsinFabricView", "html overlay failed (WebView unavailable?)", t)
        }
        invalidate()
        // UI/UX Library Expansion: (re)start the Spinner rotation ticker if this fabric has one --
        // mainHandler.postDelayed dedupes naturally here since a stale in-flight tick just
        // reschedules itself off the *new* fabric's containsKind() check next time it fires, but
        // starting explicitly on every setFabric means a freshly-added Spinner (e.g. after a
        // Warp-driven "loading=true" tap) doesn't have to wait for some other tick to notice it.
        if (node?.let { containsKind(it, Kind.SPINNER) } == true) {
            mainHandler.removeCallbacks(spinnerTicker)
            mainHandler.post(spinnerTicker)
        }
    }

    override fun onDetachedFromWindow() {
        pendingAutoNavigate?.let { navHandler.removeCallbacks(it) }
        pendingAutoNavigate = null
        armedNavKey = null // عند إعادة الإرفاق يُضبط المؤقت من جديد مع أول إطار
        mainHandler.removeCallbacks(spinnerTicker)
        remoteMediaViews.values.forEach { removeView(it); releaseMedia(it) }
        remoteMediaViews.clear()
        htmlAssistViews.values.forEach { removeView(it); it.stopLoading(); it.destroy() }
        htmlAssistViews.clear()
        lastRemoteMediaSignature = ""
        lastHtmlAssistSignature = ""
        super.onDetachedFromWindow()
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val widthMode = MeasureSpec.getMode(widthMeasureSpec)
        val widthSize = MeasureSpec.getSize(widthMeasureSpec)

        /*
         * At 100% the logical device is always fitted to the available preview width.
         * For zoom > 100%, grow the child so the ScrollView can expose the enlarged canvas.
         * Do not use Android display density here: the native Fabric is already in logical
         * preview units and previewScale() is the sole coordinate transform.
         */
        val baseScale = when (widthMode) {
            MeasureSpec.UNSPECIFIED -> 1f
            else -> widthSize.toFloat().coerceAtLeast(1f) /
                rootWidthPx.coerceAtLeast(1).toFloat()
        }
        val contentW = (rootWidthPx * baseScale * zoom).roundToInt().coerceAtLeast(1)
        val contentH = (rootHeightPx * baseScale * zoom).roundToInt().coerceAtLeast(1)

        val finalWidth = when (widthMode) {
            MeasureSpec.EXACTLY -> if (zoom <= 1f) widthSize else contentW
            MeasureSpec.AT_MOST -> min(contentW, widthSize).coerceAtLeast(suggestedMinimumWidth)
            else -> contentW.coerceAtLeast(suggestedMinimumWidth)
        }

        val heightMode = MeasureSpec.getMode(heightMeasureSpec)
        val heightSize = MeasureSpec.getSize(heightMeasureSpec)
        val finalHeight = when (heightMode) {
            MeasureSpec.EXACTLY -> if (zoom <= 1f) heightSize else contentH
            MeasureSpec.AT_MOST -> max(contentH, heightSize).coerceAtLeast(suggestedMinimumHeight)
            else -> max(contentH, suggestedMinimumHeight)
        }

        setMeasuredDimension(finalWidth, finalHeight)
    }

    // ---- كتابة مباشرة داخل الحقل (بدون نافذة منبثقة) ------------------------------------------------------
    // يصير هذا الـ View محرّر نص حقيقياً (onCreateInputConnection) فتظهر لوحة المفاتيح وتُكتب القيمة في الحقل المرسوم نفسه
    // مع مؤشّر الكتابة. كل تغيير يُرسَل فوراً عبر [onInlineEdit] إلى set_input (الذي ينقّي ويحدّث الخلية المرتبطة).
    // التنقية المحلية أدناه تطابق rin_indsin_validate.h فلا حاجة لإعادة مزامنة النص أثناء الكتابة.
    /** يُستدعى بعد كل تعديل: (اسم الخلية المرتبطة, النص الجديد). */
    var onInlineEdit: ((bind: String, text: String) -> Unit)? = null
    /** يُستدعى عند انتهاء الكتابة (Done / Back / لمس خارج الحقل). */
    var onInlineEditEnded: (() -> Unit)? = null
    private var editFocus: JSONObject? = null
    private var editBind = ""
    private var editName = ""
    private val editRect = RectF()
    private var editMultiline = false
    private val editBuf = SpannableStringBuilder()
    val isInlineEditing: Boolean get() = editFocus != null

    private fun fieldFilter(type: String, maxLen: Int) = InputFilter { source, start, end, dest, dstart, dend ->
        val sb = StringBuilder()
        for (i in start until end) {
            val c = source[i]
            val ok = when (type) {
                "number" -> c.isDigit() || ((c == '-' || c == '+') && dstart == 0 && sb.isEmpty()) ||
                    (c == '.' && !dest.contains('.') && !sb.contains('.'))
                "tel" -> c.isDigit() || c == ' ' || c == '-' || c == '(' || c == ')' || (c == '+' && dstart == 0 && sb.isEmpty())
                "email", "url" -> !c.isWhitespace()
                else -> true
            }
            if (ok) sb.append(c)
        }
        var out = sb.toString()
        if (maxLen > 0) {
            val room = maxLen - (dest.length - (dend - dstart))
            out = if (room <= 0) "" else if (out.length > room) out.substring(0, room) else out
        }
        if (out.length == end - start && out == source.subSequence(start, end).toString()) null else out
    }

    /** يبدأ الكتابة المباشرة في الحقل الموصوف بـ [focus] (JSON "focus" القادم من tap). */
    fun beginInlineEdit(focus: JSONObject) {
        val bind = focus.optString("bind")
        if (bind.isEmpty()) return
        val r = focus.optJSONArray("rect")
        val same = editFocus != null && editBind == bind
        editFocus = focus; editBind = bind; editName = focus.optString("name")
        editMultiline = focus.optBoolean("multiline")
        if (r != null && r.length() == 4) editRect.set(r.optDouble(0).toFloat(), r.optDouble(1).toFloat(),
            (r.optDouble(0) + r.optDouble(2)).toFloat(), (r.optDouble(1) + r.optDouble(3)).toFloat())
        if (!same) {
            editBuf.setFilters(arrayOf(fieldFilter(focus.optString("inputType"), focus.optInt("maxLength", 0))))
            editBuf.replace(0, editBuf.length, "")
            editBuf.append(focus.optString("value"))
        }
        isFocusable = true; isFocusableInTouchMode = true
        requestFocus()
        val imm = context.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager
        imm.restartInput(this)
        imm.showSoftInput(this, InputMethodManager.SHOW_IMPLICIT)
        scrollEditIntoView()
        invalidate()
    }

    fun endInlineEdit() {
        if (editFocus == null) return
        editFocus = null
        val imm = context.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager
        imm.hideSoftInputFromWindow(windowToken, 0)
        clearFocus()
        onInlineEditEnded?.invoke()
        invalidate()
    }

    private fun scrollEditIntoView() {
        val s = previewScale()
        val pad = (24 * resources.displayMetrics.density).toInt()
        postDelayed({
            if (editFocus != null) requestRectangleOnScreen(android.graphics.Rect(
                (editRect.left * s).toInt(), (editRect.top * s).toInt() - pad,
                (editRect.right * s).toInt(), (editRect.bottom * s).toInt() + pad), true)
        }, 250)
    }

    private fun pushEdit() {
        onInlineEdit?.invoke(editBind, editBuf.toString())
        invalidate()
    }

    override fun onCheckIsTextEditor(): Boolean = editFocus != null

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection? {
        val f = editFocus ?: return null
        val type = f.optString("inputType")
        outAttrs.inputType = when {
            f.optBoolean("secure") -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
            editMultiline -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
            type == "email" -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS
            type == "number" -> InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_FLAG_DECIMAL or InputType.TYPE_NUMBER_FLAG_SIGNED
            type == "tel" -> InputType.TYPE_CLASS_PHONE
            type == "url" -> InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            else -> InputType.TYPE_CLASS_TEXT
        }
        outAttrs.imeOptions = if (editMultiline) EditorInfo.IME_FLAG_NO_FULLSCREEN
            else (if (type == "search") EditorInfo.IME_ACTION_SEARCH else EditorInfo.IME_ACTION_DONE) or EditorInfo.IME_FLAG_NO_FULLSCREEN
        outAttrs.initialSelStart = editBuf.length; outAttrs.initialSelEnd = editBuf.length
        android.text.Selection.setSelection(editBuf, editBuf.length)
        return object : BaseInputConnection(this, true) {
            override fun getEditable(): Editable = editBuf
            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean =
                super.commitText(text, newCursorPosition).also { pushEdit() }
            override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean =
                super.setComposingText(text, newCursorPosition).also { pushEdit() }
            override fun finishComposingText(): Boolean = super.finishComposingText().also { pushEdit() }
            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean =
                super.deleteSurroundingText(beforeLength, afterLength).also { pushEdit() }
            override fun setSelection(start: Int, end: Int): Boolean = super.setSelection(start, end).also { invalidate() }
            override fun performEditorAction(actionCode: Int): Boolean { endInlineEdit(); return true }
            override fun sendKeyEvent(event: KeyEvent): Boolean {
                if (event.action != KeyEvent.ACTION_DOWN) return true
                when (event.keyCode) {
                    KeyEvent.KEYCODE_DEL -> {
                        val a = android.text.Selection.getSelectionStart(editBuf).coerceAtLeast(0)
                        val b = android.text.Selection.getSelectionEnd(editBuf).coerceAtLeast(0)
                        if (a != b) editBuf.delete(min(a, b), max(a, b))
                        else if (a > 0) editBuf.delete(a - 1, a)
                        pushEdit()
                    }
                    KeyEvent.KEYCODE_ENTER -> if (editMultiline) { commitText("\n", 1) } else endInlineEdit()
                    else -> { val ch = event.unicodeChar; if (ch != 0) commitText(String(Character.toChars(ch)), 1) }
                }
                return true
            }
        }
    }

    override fun onKeyPreIme(keyCode: Int, event: KeyEvent): Boolean {
        if (editFocus != null && keyCode == KeyEvent.KEYCODE_BACK && event.action == KeyEvent.ACTION_UP) { endInlineEdit(); return true }
        return super.onKeyPreIme(keyCode, event)
    }

    /** بعد كل fabric جديد: تتبّع الحقل إن تحرّك (نفس الاسم، الأقرب إلى المستطيل السابق). */
    private fun trackEditRect(root: JSONObject?) {
        if (editFocus == null || root == null) return
        var best: JSONObject? = null; var bestD = Float.MAX_VALUE
        fun walk(n: JSONObject) {
            if (n.optString("name") == editName) {
                val d = Math.abs(n.optDouble("x").toFloat() - editRect.left) + Math.abs(n.optDouble("y").toFloat() - editRect.top)
                if (d < bestD) { bestD = d; best = n }
            }
            n.optJSONArray("children")?.let { for (i in 0 until it.length()) it.optJSONObject(i)?.let(::walk) }
        }
        walk(root)
        best?.let { editRect.set(it.optDouble("x").toFloat(), it.optDouble("y").toFloat(),
            (it.optDouble("x") + it.optDouble("w")).toFloat(), (it.optDouble("y") + it.optDouble("h")).toFloat()) }
    }
    private fun isEditingNode(rect: RectF) = editFocus != null && Math.abs(rect.left - editRect.left) < 1f && Math.abs(rect.top - editRect.top) < 1f

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        canvas.save()
        canvas.scale(previewScale(), previewScale())
        // Hard device-boundary clip (احترافي/حدود الشاشة): the native layout engine is not
        // guaranteed to keep every Strand's box inside the root's declared w/h — a Row whose
        // children's natural widths sum past the container (no wrap/shrink yet on the native
        // side), a shadow/border on the last node in a Column, or a stray overlay box are all
        // real cases that previously bled straight past the device frame's rounded corners and
        // out to whatever this View happened to be measured at (see IndsinPreviewActivity's
        // device-frame background). Clipping here means the *worst* a layout bug can do is get
        // visually cut at the phone's edge — exactly where a real device would cut it — instead
        // of spilling into the surrounding preview chrome and looking broken/unbounded.
        canvas.clipRect(0f, 0f, rootWidthPx.toFloat(), rootHeightPx.toFloat())

        canvasColor?.let { c ->
            fillPaint.shader = null; fillPaint.clearShadowLayer(); fillPaint.color = c
            val c2 = canvasColor2
            val full = RectF(0f, 0f, rootWidthPx.toFloat(), rootHeightPx.toFloat())
            if (c2 != null) fillPaint.shader = gradientShader(full, c, c2, canvasAngle, canvasStops)
            canvas.drawRect(full, fillPaint)
            fillPaint.shader = null
        }

        val root = fabric
        if (root != null && showLayers) {
            fillPaint.shader = null; fillPaint.clearShadowLayer(); fillPaint.color = Color.rgb(16, 17, 24)
            canvas.drawRect(0f, 0f, rootWidthPx.toFloat(), rootHeightPx.toFloat(), fillPaint)
            drawLayers(canvas, root, 0)
            drawLayerLegend(canvas, root)
        } else if (root != null) {
            drawNode(canvas, root)
        }

        // Overlay Engine (rin_indsin_overlay.h): paint the overlay layer strictly after the main
        // document, in its own back-to-front order — a real second z-layer, not a hope that the
        // Fabric's own tree order happened to put Dialog/Tooltip last (see drawNode's own
        // overlayNames skip below for the other half of this). Each modal entry's scrim is drawn
        // immediately before that entry's own subtree, matching native paintWithOverlay()'s order.
        if (root != null && !showLayers) {
            for (entry in overlayEntries) {
                if (entry.optBoolean("scrim", false)) {
                    entry.optJSONObject("scrimRect")?.let { r ->
                        val rx = r.optDouble("x", 0.0).toFloat(); val ry = r.optDouble("y", 0.0).toFloat()
                        val rw = r.optDouble("w", 0.0).toFloat(); val rh = r.optDouble("h", 0.0).toFloat()
                        fillPaint.shader = null; fillPaint.clearShadowLayer()
                        fillPaint.color = scrimColor
                        canvas.drawRect(rx, ry, rx + rw, ry + rh, fillPaint)
                    }
                }
                val name = entry.optString("name")
                findNodeByName(root, name)?.let { overlayNode -> drawNode(canvas, overlayNode, skipOverlays = false) }
            }
        }

        if (showGrid) drawGrid(canvas)
        if (showSafeArea) drawSafeArea(canvas)
        if (showBounds) fabric?.let { drawAllBounds(canvas, it) }
        inspectedNode?.let { drawInspectHighlight(canvas, it) }

        canvas.restore()
    }

    /** Finds the first node (pre-order) whose `name` equals [target] — mirrors the native side's
     * findStrandByName() in rin_indsin_overlay.h, used the same way: correlating an overlay entry
     * back to its Fabric node. */
    private fun findNodeByName(node: JSONObject, target: String): JSONObject? {
        if (target.isEmpty()) return null
        if (node.optString("name") == target) return node
        val children = node.optJSONArray("children") ?: return null
        for (i in 0 until children.length()) {
            val child = children.optJSONObject(i) ?: continue
            findNodeByName(child, target)?.let { return it }
        }
        return null
    }

    // ---- tree walk ----

    /**
     * [skipOverlays] is true for the main document walk (so an open Dialog / anchored Tooltip —
     * named in [overlayNames] — and everything under it is skipped here and drawn only once,
     * later, by [onDraw]'s explicit overlay pass) and false when [onDraw] calls back into this
     * function to actually draw that overlay's own subtree.
     */
    /** `opacity=` (0..1 or N%): the whole node subtree is composited at that alpha (mirrors indsin::applyBoxStyling). */
    private val reportedDrawErrors = HashSet<String>()

    private fun drawNode(canvas: Canvas, node: JSONObject, skipOverlays: Boolean = true) {
        val saved = canvas.save()
        try {
            drawNodeGuarded(canvas, node, skipOverlays)
        } catch (t: Throwable) {
            // An exception thrown from onDraw kills the whole app; isolate it to this node (its
            // subtree is skipped) and log once per distinct failure instead of every frame.
            val key = "${node.optString("kind")}:${t.javaClass.simpleName}:${t.message}"
            if (reportedDrawErrors.size < 64 && reportedDrawErrors.add(key)) {
                android.util.Log.e("IndsinFabricView", "draw failed for ${node.optString("kind")} '${node.optString("name")}' (line ${node.optInt("line", 0)})", t)
            }
        } finally {
            canvas.restoreToCount(saved)
        }
    }

    private fun drawNodeGuarded(canvas: Canvas, node: JSONObject, skipOverlays: Boolean = true) {
        val wa = node.optJSONObject("attrs")
        // Web Layout Concepts: display=none/hidden/visibility=hidden/_collision_hidden لا يُرسم (الهندسة محسوبة أصلاً في المحرك).
        if (wa != null && webHidden(wa)) return
        val tf = if (wa != null) webTransform(wa, node) else null
        val clipAxes = if (wa != null) webClipAxes(wa) else 0
        if (tf == null && clipAxes == 0) { drawNodeOpacity(canvas, node, skipOverlays); return }
        val save = canvas.save()
        try {
            val x = node.optDouble("x", 0.0).toFloat(); val y = node.optDouble("y", 0.0).toFloat()
            val w = node.optDouble("w", 0.0).toFloat(); val h = node.optDouble("h", 0.0).toFloat()
            if (tf != null) { // الإزاحة تُطبَّق في المحرك؛ هنا التدوير والتحجيم حول المركز فقط
                val cx = x + w / 2f; val cy = y + h / 2f
                if (tf[2] != 0f) canvas.rotate(tf[2], cx, cy)
                if (tf[0] != 1f || tf[1] != 1f) canvas.scale(tf[0], tf[1], cx, cy)
            }
            if (clipAxes != 0) {
                val inf = 1e6f
                val l = if (clipAxes and 1 != 0) x else -inf; val r = if (clipAxes and 1 != 0) x + w else inf
                val t = if (clipAxes and 2 != 0) y else -inf; val b = if (clipAxes and 2 != 0) y + h else inf
                canvas.clipRect(l, t, r, b)
            }
            drawNodeOpacity(canvas, node, skipOverlays)
        } finally { canvas.restoreToCount(save) }
    }

    /** Web Layout Concepts helpers — mirror indsin::webCollapsed/webInvisible/webReadTransform/webClipAxes (rin_indsin_webcore.h). */
    private fun attrTruthy(v: String?): Boolean { val t = v?.trim()?.lowercase() ?: return false; return t == "true" || t == "1" || t == "yes" || t == "on" }
    private fun webHidden(a: JSONObject): Boolean {
        if (a.optString("display").trim().lowercase() == "none") return true
        if (attrTruthy(a.optString("hidden")) || attrTruthy(a.optString("_collision_hidden"))) return true
        val vis = a.optString("visibility").trim().lowercase()
        return vis == "hidden" || vis == "collapse"
    }
    private fun webClipAxes(a: JSONObject): Int {
        fun clips(k: String): Boolean { val t = a.optString(k).trim().lowercase(); return t == "hidden" || t == "clip" || t == "scroll" || t == "auto" || t == "scroll-x" || t == "scroll-both" }
        fun scrolls(k: String): Boolean { val t = a.optString(k).trim().lowercase(); return attrTruthy(t) || t == "scroll" || t == "auto" }
        val all = clips("overflow") || attrTruthy(a.optString("clip")) || attrTruthy(a.optString("scroll_container"))
        var r = 0
        if (all || clips("overflow_x") || scrolls("scroll_x")) r = r or 1
        if (all || clips("overflow_y") || scrolls("scroll_y") || scrolls("overflow")) r = r or 2
        return r
    }
    /** [scaleX, scaleY, rotateDeg] أو null إن لم يوجد تدوير/تحجيم (translate يطبّقه المحرك على الهندسة). */
    private fun webTransform(a: JSONObject, node: JSONObject): FloatArray? {
        var sx = 1f; var sy = 1f; var rot = 0f
        fun num(t: String): Float? = t.trim().lowercase().removeSuffix("deg").removeSuffix("px").toFloatOrNull()
        val src = a.optString("transform").lowercase()
        if (src.isNotBlank()) Regex("([a-z-]+)\\(([^)]*)\\)").findAll(src).forEach { m ->
            val args = m.groupValues[2].split(",").map { it.trim() }
            when (m.groupValues[1]) {
                "rotate" -> num(args.getOrElse(0) { "" })?.let { rot += it }
                "scale" -> num(args.getOrElse(0) { "" })?.let { v -> sx *= v; sy *= (num(args.getOrElse(1) { "" }) ?: v) }
                "scalex", "scale-x" -> num(args.getOrElse(0) { "" })?.let { sx *= it }
                "scaley", "scale-y" -> num(args.getOrElse(0) { "" })?.let { sy *= it }
            }
        }
        a.optString("rotate").takeIf { it.isNotBlank() }?.let { num(it)?.let { v -> rot += v } }
        a.optString("scale").takeIf { it.isNotBlank() }?.let { num(it)?.let { v -> sx *= v; sy *= v } }
        a.optString("scale_x").takeIf { it.isNotBlank() }?.let { num(it)?.let { v -> sx *= v } }
        a.optString("scale_y").takeIf { it.isNotBlank() }?.let { num(it)?.let { v -> sy *= v } }
        return if (sx == 1f && sy == 1f && rot == 0f) null else floatArrayOf(sx, sy, rot)
    }

    private fun drawNodeOpacity(canvas: Canvas, node: JSONObject, skipOverlays: Boolean = true) {
        val op = fraction(node.optJSONObject("attrs")?.optString("opacity"))
        if (op != null && op < 0.999f) {
            val x = node.optDouble("x", 0.0).toFloat(); val y = node.optDouble("y", 0.0).toFloat()
            val w = node.optDouble("w", 0.0).toFloat(); val h = node.optDouble("h", 0.0).toFloat()
            val pad = 64f // room for shadows / outlines drawn outside the box
            val sc = canvas.saveLayerAlpha(x - pad, y - pad, x + w + pad, y + h + pad, (op.coerceIn(0f, 1f) * 255).toInt())
            try { drawNodeCore(canvas, node, skipOverlays) } finally { canvas.restoreToCount(sc) }
        } else drawNodeCore(canvas, node, skipOverlays)
    }

    private fun fraction(raw: String?): Float? {
        if (raw.isNullOrBlank()) return null
        val t = raw.trim()
        return if (t.endsWith("%")) t.dropLast(1).toFloatOrNull()?.div(100f) else t.toFloatOrNull()
    }

    private fun drawNodeCore(canvas: Canvas, node: JSONObject, skipOverlays: Boolean = true) {
        if (skipOverlays && overlayNames.contains(node.optString("name"))) return
        val kind = node.optString("kind")
        val x = node.optDouble("x", 0.0).toFloat()
        val y = node.optDouble("y", 0.0).toFloat()
        val w = node.optDouble("w", 0.0).toFloat()
        val h = node.optDouble("h", 0.0).toFloat()
        val attrs = node.optJSONObject("attrs") ?: JSONObject()
        val rect = RectF(x, y, x + w, y + h)
        // The engine's own resolved color for this node (tone=/color=<role>/@theme= already
        // baked in) — used below in place of each kind's hardcoded default so the preview
        // reflects what the code actually specifies, not just a literal color="#RRGGBB". Null
        // (old/cached session) means "fall back to the hardcoded default exactly as before".
        val resolved = resolvedColor(node)

        when (kind) {
            // `format=` is a plain generic attr (see rin_indsin_paint.h's fabricToJson — every
            // attrs.attrs key/value round-trips as-is, no native change needed) set by
            // sendMessage()/botReply()/botReplyMarkdown()/botReplyCode() (rin_interpreter.cpp) on
            // a chat message's `format` field: "text" (default)/"markdown"/"code". A chat-bubble
            // Text node binds its own `format=` attr to that same field (e.g.
            // `format = msg["format"];`) so the bubble renders accordingly — no StrandKind change
            // needed, this is still an ordinary Text node.
            Kind.TEXT -> when (attrs.optString("format")) {
                "code" -> drawCodeText(canvas, rect, attrs, attrs.optString("text"), defaultText)
                "markdown" -> drawMarkdownText(canvas, rect, attrs, attrs.optString("text"), resolved ?: defaultText)
                else -> drawText(canvas, rect, attrs, attrs.optString("text"), resolved ?: defaultText)
            }
            Kind.DIVIDER -> drawDivider(canvas, rect, attrs, resolved ?: defaultDivider)
            Kind.IMAGE -> drawImage(canvas, rect, attrs)
            Kind.BUTTON -> {
                drawBox(canvas, rect, attrs, resolved ?: defaultButton, defaultRadius = 10f)
                // The .rin language's documented Button syntax writes the caption as `text=`
                // (see examples/elements_container_loop.rin: `@element.button=run text="Run";`)
                // and the native engine's own buttonDisplayLabel() (rin_indsin_paint.h) reads
                // `label=` first and falls back to `text=` -- so a Button written the documented
                // way renders correctly in the real export. This preview was missing that same
                // fallback and only ever read `label`, so any Button using `text=` (the common
                // case) rendered with no caption at all here, even though it worked everywhere else.
                val label = attrs.optString("label").ifBlank { attrs.optString("text") }
                drawText(canvas, rect, attrs, label, Color.WHITE, centered = true, boldHint = true, singleLine = true)
            }
            Kind.CARD -> {
                drawBox(canvas, rect, attrs, resolved ?: defaultCard, defaultRadius = 14f)
                drawCardContent(canvas, rect, attrs)
            }
            Kind.OBJECT -> drawBox(canvas, rect, attrs, resolved ?: defaultCard, defaultRadius = 12f)

            // ---- new kinds ----
            Kind.HEADER, Kind.TOPBAR, Kind.BOTTOMBAR -> drawBox(canvas, rect, attrs, resolved ?: defaultBar, defaultRadius = 0f)
            Kind.DRAWER -> {
                if (rect.width() > 0f) {
                    drawBox(canvas, rect, attrs, resolved ?: defaultDrawer, defaultRadius = 0f)
                    // subtle edge shadow so an open drawer reads as "above" the content behind it
                    fillPaint.shader = null; fillPaint.clearShadowLayer()
                    fillPaint.color = Color.argb(70, 0, 0, 0)
                    canvas.drawRect(rect.right, rect.top, rect.right + 6f, rect.bottom, fillPaint)
                }
            }
            Kind.MENU -> if (rect.width() > 0f) drawBox(canvas, rect, attrs, resolved ?: defaultCard, defaultRadius = 10f)
            Kind.MENUITEM -> {
                drawBox(canvas, rect, attrs, resolved ?: defaultCard, defaultRadius = 0f)
                drawText(canvas, rect, attrs, attrs.optString("label").ifBlank { attrs.optString("text") }, defaultText, singleLine = true)
            }
            Kind.TABLE -> drawTable(canvas, rect, node, attrs)
            Kind.TABLEROW -> { /* cells are children; the header/grid lines are drawn by Table itself */ }
            Kind.VIDEO -> drawVideoPreview(canvas, rect, attrs)
            Kind.AUDIO -> drawMediaPlaceholder(canvas, rect, attrs, "♪", mediaSource(attrs))
            Kind.WEBVIEW -> drawMediaPlaceholder(canvas, rect, attrs, "🌐", mediaSource(attrs))
            Kind.SCAFFOLD -> { /* pure layout container: TopBar/Content/BottomBar/Drawer children draw themselves */ }
            Kind.SPLASH -> drawBox(canvas, rect, attrs, resolved ?: defaultContainer, defaultRadius = 0f)
            Kind.BANNER -> {
                // A Banner is a padded box (like Card) whose default fill depends on its `type`
                // attr (info/success/warning/error/action/progress/custom) rather than one fixed
                // color; an explicit tone=/color= on the strand still wins — [resolved] already
                // carries that resolution (see indsin::resolveColor()'s BANNER-specific fallback).
                if (rect.width() > 0f && rect.height() > 0f) {
                    drawBox(canvas, rect, attrs, resolved ?: bannerTypeColor(attrs.optString("type")), defaultRadius = 12f)
                }
            }
            Kind.DIALOG -> {
                // Overlay Engine (rin_indsin_overlay.h): when closed, w/h are 0 and this draws
                // nothing, same as any other zero-size Strand. When open, drawNode is reached
                // for this node a second time from onDraw's explicit overlay pass (never from
                // the normal recursive walk, which skips it via overlayNames) at its corrected,
                // scrim-backed, viewport-centered position.
                if (rect.width() > 0f && rect.height() > 0f) {
                    drawBox(canvas, rect, attrs, resolved ?: defaultDialog, defaultRadius = 16f)
                }
            }
            Kind.TOOLTIP -> {
                if (rect.width() > 0f && rect.height() > 0f) {
                    drawBox(canvas, rect, attrs, resolved ?: defaultTooltip, defaultRadius = 6f)
                    drawText(canvas, rect, attrs, attrs.optString("text"), defaultText, centered = true, singleLine = true)
                }
            }

            // Badge (rin_indsin_layout.h's measureBadge): a small self-contained pill + label, not
            // a plain box -- previously had no case here at all, so it silently fell into the
            // generic else-branch below (a flat, square-cornered, unlabeled box), which is why a
            // Badge rendered as an empty dark rectangle instead of its "Beta"/"جديد" text.
            Kind.BADGE -> {
                if (rect.width() > 0f && rect.height() > 0f) {
                    val tone = resolved ?: toneColor(attrs.optString("tone").ifBlank { "primary" })
                    drawBox(canvas, rect, attrs, tone, defaultRadius = rect.height() / 2f)
                    drawText(canvas, rect, attrs, attrs.optString("text"), Color.WHITE, centered = true, boldHint = true, singleLine = true)
                }
            }

            // Spacer: a pure layout strand (flexible empty gap) -- must draw nothing, same as the
            // native Dye backend. Previously had no case here either, so it fell into the generic
            // else-branch and painted a solid, visible box exactly where it should have been
            // blank space (the stray rectangle artifacts inside gradient header/nav rows).
            Kind.SPACER -> { /* intentionally draws nothing */ }

            // ---- live-preview parity pass: see the Kind object's comment for why these were
            // missing. Each reuses the same field/control drawing this pass adds below. ----
            Kind.INPUT -> drawField(canvas, rect, attrs, singleLine = true, monospace = false)
            Kind.TEXTAREA -> drawField(canvas, rect, attrs, singleLine = false, monospace = false)
            Kind.PROGRESS -> drawProgress(canvas, rect, attrs, resolved)
            Kind.CHECKBOX -> drawCheckbox(canvas, rect, attrs, resolved)
            Kind.SWITCH -> drawSwitch(canvas, rect, attrs, resolved)
            Kind.AVATAR -> drawAvatar(canvas, rect, attrs, resolved)
            Kind.TABS -> { /* pure row of TabItem children -- they draw their own selected state */ }
            Kind.TABITEM -> drawTabItem(canvas, rect, attrs)
            Kind.ICON -> drawIcon(canvas, rect, attrs, resolved ?: defaultText)
            Kind.ICONBUTTON -> {
                drawBox(canvas, rect, attrs, resolved ?: defaultButton, defaultRadius = min(rect.width(), rect.height()) / 2f)
                drawIcon(canvas, rect, attrs, Color.WHITE)
            }

            // Ready-elements expansion (docs/RIN_ELEMENTS.md):
            Kind.LINK -> drawLink(canvas, rect, attrs, resolved)
            Kind.RADIO -> drawRadio(canvas, rect, attrs, resolved)
            Kind.SLIDER -> drawSlider(canvas, rect, attrs, resolved)
            Kind.DATE -> drawField(canvas, rect, attrs, singleLine = true, monospace = false, kindType = "date")
            Kind.TIME -> drawField(canvas, rect, attrs, singleLine = true, monospace = false, kindType = "time")
            Kind.SEARCH, Kind.SELECT -> drawField(canvas, rect, attrs, singleLine = true, monospace = false)
            Kind.FILE -> drawField(canvas, rect, attrs, singleLine = true, monospace = false,
                emptyPlaceholder = "لم يتم اختيار ملف")
            Kind.CODE_EDITOR -> drawField(canvas, rect, attrs, singleLine = false, monospace = true)
            Kind.CALCULATOR -> {
                drawBox(canvas, rect, attrs, resolved ?: defaultCard, defaultRadius = 14f)
                if ((node.optJSONArray("children")?.length() ?: 0) == 0 && rect.width() > 0f && rect.height() > 0f) {
                    drawText(canvas, rect, attrs, "🖩", defaultText, centered = true, singleLine = true)
                }
            }
            Kind.LIST -> { /* plain Column of rows -- children draw themselves */ }
            Kind.LISTITEM -> drawBox(canvas, rect, attrs, resolved ?: defaultContainer, defaultRadius = 0f)

            // ---- UI/UX Library Expansion ----
            // Tag: pill background only -- its Text label + optional close Button are real
            // synthesized children (rin_indsin_components_ext.h) that draw themselves through the
            // normal recursion right below this `when`, same relationship Button's own label has.
            Kind.TAG -> if (rect.width() > 0f && rect.height() > 0f) {
                val tone = resolved ?: toneColor(attrs.optString("tone").ifBlank { "primary" })
                drawBox(canvas, rect, attrs, tone, defaultRadius = rect.height() / 2f)
            }
            Kind.KBD -> if (rect.width() > 0f && rect.height() > 0f) {
                drawBox(canvas, rect, attrs, defaultFieldBg, defaultRadius = min(4f, min(rect.width(), rect.height()) / 3f))
                strokePaint.color = defaultFieldBorder; strokePaint.strokeWidth = 1.5f
                canvas.drawRoundRect(rect, min(4f, min(rect.width(), rect.height()) / 3f), min(4f, min(rect.width(), rect.height()) / 3f), strokePaint)
                strokePaint.strokeWidth = 1.2f
                drawText(canvas, rect, attrs, attrs.optString("text"), defaultText, centered = true, singleLine = true)
            }
            Kind.RATING -> drawRating(canvas, rect, attrs)
            Kind.SKELETON -> if (rect.width() > 0f && rect.height() > 0f) {
                drawBox(canvas, rect, attrs, defaultTrack, defaultRadius = min(4f, min(rect.width(), rect.height()) / 2f))
            }
            Kind.SPINNER -> drawSpinner(canvas, rect, attrs, resolved)
            Kind.DONUT_CHART -> drawDonutChart(canvas, rect, attrs)
            Kind.SPARKLINE -> drawSparkline(canvas, rect, attrs, resolved)
            Kind.BAR_CHART -> drawBarChart(canvas, rect, attrs)
            Kind.PROGRESS_RING -> drawProgressRing(canvas, rect, attrs, resolved)
            Kind.STEPS -> { /* connector line drawn per-StepItem below; children draw themselves */ }
            Kind.STEPITEM -> drawStepItem(canvas, rect, attrs)
            Kind.TIMELINE -> { /* connector implied by consecutive dots; children draw themselves */ }
            Kind.TIMELINEITEM -> drawTimelineItem(canvas, rect, attrs)
            Kind.BREADCRUMB, Kind.PAGINATION -> { /* plain Row of real synthesized Text/Button children -- they draw themselves */ }

            else -> {
                // Plain layout containers are transparent unless given an explicit fill (mirrors
                // indsin::Dye::paintIntoImpl) so the canvas color shows through; old engines (no canvas info) keep the fill.
                val plain = kind == Kind.COLUMN || kind == Kind.ROW || kind == Kind.STACK || kind in Kind.COLLAPSIBLE
                val explicitFill = attrs.has("bg") || attrs.has("color") || attrs.has("background") || attrs.has("tone")
                val fill = if (plain && !explicitFill && canvasColor != null) Color.TRANSPARENT else (resolved ?: defaultContainer)
                drawBox(canvas, rect, attrs, fill, defaultRadius = 0f, borderColorFallback = resolvedBorderColor(node) ?: Color.WHITE) // Column/Row/Stack/Box/Grid/Wrap/Custom
            }
        }

        // Table draws its own header + cell children explicitly (needs column geometry), so it
        // walks its rows itself below and must not also be recursed into generically.
        if (kind == Kind.TABLE) return

        val children = node.optJSONArray("children")
        if (children != null) {
            // ZIndex/Layer: ترتيب رسم ثابت تصاعدي حسب z (الهندسة لا تتأثر)
            val order = (0 until children.length()).toMutableList()
            fun zOf(i: Int): Int {
                val a = children.optJSONObject(i)?.optJSONObject("attrs") ?: return 0
                val raw = a.optString("z").ifBlank { a.optString("layer") }.trim().lowercase()
                return raw.toDoubleOrNull()?.toInt() ?: when (raw) {
                    "raised" -> 10; "dropdown" -> 100; "sticky" -> 200; "drawer" -> 300; "dialog" -> 400; "toast" -> 500; "tooltip" -> 600; else -> 0 }
            }
            if (order.any { zOf(it) != 0 }) order.sortBy { zOf(it) } // sortBy ثابت (stable)
            for (i in order) drawNode(canvas, children.optJSONObject(i) ?: continue, skipOverlays)
        }
        drawScrollBars(canvas, rect, attrs, node)
    }

    /** ScrollBar: مؤشر رفيع عندما يتجاوز المحتوى نافذة حاوية التمرير (يكتب المحرك الحقول scrollContentW وscrollContentH وscrollOffX وscrollOffY في JSON). */
    private fun drawScrollBars(canvas: Canvas, rect: RectF, attrs: JSONObject, node: JSONObject) {
        val bar = attrs.optString("scroll_bar", "auto").trim().lowercase()
        if (bar == "hidden" || bar == "none" || bar == "false") return
        val ch = node.optDouble("scrollContentH", 0.0).toFloat(); val cw = node.optDouble("scrollContentW", 0.0).toFloat()
        val th = if (bar == "thick") 6f else 3f
        fillPaint.shader = null; fillPaint.clearShadowLayer(); fillPaint.color = Color.argb(140, 160, 160, 175)
        if (ch > rect.height() + 0.5f && rect.height() > 0f) {
            val maxOff = ch - rect.height(); val thumb = maxOf(16f, rect.height() * rect.height() / ch)
            val y = rect.top + (rect.height() - thumb) * (node.optDouble("scrollOffY", 0.0).toFloat() / maxOff)
            canvas.drawRoundRect(rect.right - th - 2f, y, rect.right - 2f, y + thumb, th / 2f, th / 2f, fillPaint)
        }
        if (cw > rect.width() + 0.5f && rect.width() > 0f) {
            val maxOff = cw - rect.width(); val thumb = maxOf(16f, rect.width() * rect.width() / cw)
            val x = rect.left + (rect.width() - thumb) * (node.optDouble("scrollOffX", 0.0).toFloat() / maxOff)
            canvas.drawRoundRect(x, rect.bottom - th - 2f, x + thumb, rect.bottom - 2f, th / 2f, th / 2f, fillPaint)
        }
    }

    /**
     * New: renders a `<Table columns="A,B,C">` — shaded header row using the column labels, thin
     * grid lines, then each TableRow's cell children drawn at the geometry the native Indsin already
     * computed for them (see `layoutTable` in rin_indsin_layout.h). This is the render backing
     * "printing"/displaying tables; exporting that same grid to an actual printer/PDF is a
     * host-app feature layered on top (e.g. via Android's PrintManager) using this same geometry.
     */
    private fun drawTable(canvas: Canvas, rect: RectF, node: JSONObject, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val fontSize = resolveFontSize(attrs, 14f)
        val rowH = fontSize * 1.4f + 12f
        val columns = attrs.optString("columns").split(',').map { it.trim() }.filter { it.isNotEmpty() }

        fillPaint.shader = null; fillPaint.clearShadowLayer()

        var headerBottom = rect.top
        if (columns.isNotEmpty()) {
            val headerRect = RectF(rect.left, rect.top, rect.right, rect.top + rowH)
            fillPaint.color = defaultTableHeaderBg
            canvas.drawRect(headerRect, fillPaint)
            val perColW = rect.width() / columns.size
            for ((i, label) in columns.withIndex()) {
                val cellRect = RectF(rect.left + i * perColW, headerRect.top, rect.left + (i + 1) * perColW, headerRect.bottom)
                drawText(canvas, cellRect, attrs, label, defaultText, boldHint = true, singleLine = true)
            }
            headerBottom = headerRect.bottom
            strokePaint.color = defaultTableLine
            strokePaint.strokeWidth = 1f
            canvas.drawLine(rect.left, headerBottom, rect.right, headerBottom, strokePaint)
        }

        // Row separators + each row's own cells (the cells are real Fabric children with their
        // own geometry, so just recurse into them normally after drawing the separator line).
        val children = node.optJSONArray("children") ?: return
        for (i in 0 until children.length()) {
            val row = children.optJSONObject(i) ?: continue
            val ry = row.optDouble("y", 0.0).toFloat()
            strokePaint.color = defaultTableLine
            canvas.drawLine(rect.left, ry, rect.right, ry, strokePaint)
            drawNode(canvas, row)
        }
    }

    /** New: shared placeholder for Video/Audio/WebView(incl. YouTube links) — a dark box with a
     * play/link glyph and the src URL/label, matching how Image already previews as a placeholder
     * rather than a decoded bitmap (the real player/embed is a host-app runtime concern). */
    private fun drawMediaPlaceholder(canvas: Canvas, rect: RectF, attrs: JSONObject, glyph: String, src: String) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = defaultMedia
        val radius = 8f
        canvas.drawRoundRect(rect, radius, radius, fillPaint)

        textPaint.color = Color.argb(220, 255, 255, 255)
        textPaint.textSize = min(rect.height() * 0.35f, 28f)
        textPaint.isFakeBoldText = false
        val gw = textPaint.measureText(glyph)
        canvas.drawText(glyph, rect.left + (rect.width() - gw) / 2f, rect.top + rect.height() / 2f - (textPaint.descent() + textPaint.ascent()) / 2f, textPaint)

        if (src.isNotBlank()) {
            drawText(canvas, RectF(rect.left + 6f, rect.bottom - 18f, rect.right - 6f, rect.bottom - 2f),
                attrs, src, Color.argb(200, 255, 255, 255), singleLine = true)
        }
    }

    /** (blur px, y offset px, color) for elevation=/shadow=/shadowColor=/shadowY=, or null when the box has no shadow. */
    private fun shadowOf(attrs: JSONObject, shadowBlurAttr: Float?): Triple<Float, Float, Int>? {
        val table = arrayOf(floatArrayOf(0f, 0f, 0f), floatArrayOf(2f, 1f, .12f), floatArrayOf(4f, 2f, .14f),
            floatArrayOf(8f, 4f, .16f), floatArrayOf(16f, 8f, .18f), floatArrayOf(24f, 12f, .22f))
        var blur = 0f; var dy = 0f; var alpha = 0
        val e = attrs.optString("elevation")
        val lvl = when (e) { "none" -> 0; "xs" -> 1; "sm" -> 2; "md" -> 3; "lg" -> 4; "xl" -> 5; else -> e.toFloatOrNull()?.toInt() ?: -1 }
        if (lvl > 0) { val t = table[lvl.coerceAtMost(5)]; blur = t[0]; dy = t[1]; alpha = Math.round(t[2] * 255f * 2f) }
        if (shadowBlurAttr != null && shadowBlurAttr > 0f) { blur = shadowBlurAttr; dy = shadowBlurAttr / 2.5f; alpha = 120 }
        if (blur <= 0f) return null
        var color = Color.argb(alpha, 0, 0, 0)
        val sc = attrs.optString("shadowColor").takeIf { it.isNotBlank() }
        if (sc != null) { val c = parseHexColor(sc, color); color = if (Color.alpha(c) == 255) Color.argb(maxOf(alpha, 90), Color.red(c), Color.green(c), Color.blue(c)) else c }
        attrs.optString("shadowY").toFloatOrNull()?.let { dy = it }
        return Triple(blur, dy, color)
    }

    private fun drawBox(canvas: Canvas, rect: RectF, attrs: JSONObject, fallback: Int, defaultRadius: Float, borderColorFallback: Int = Color.WHITE) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val shape = attrs.optString("shape")
        val radius = if (shape == "circle" || shape == "pill") min(rect.width(), rect.height()) / 2f
                     else (attrs.optString("radius").toFloatOrNull() ?: defaultRadius)
        val shadow = attrs.optString("shadow").toFloatOrNull()
        val gradient = attrs.optString("gradient").takeIf { it.contains(',') }

        fillPaint.shader = null
        fillPaint.clearShadowLayer()

        if (gradient != null) {
            // "c1,c2[,c3…][,angle]": leading entries are colors (equally spaced), one trailing number is the CSS angle.
            val parts = gradient.split(',').map { it.trim() }
            val gAngle = parts.lastOrNull()?.toFloatOrNull()
            val colorParts = if (gAngle != null) parts.dropLast(1) else parts
            val cols = colorParts.map { parseHexColor(it, fallback) }.toIntArray()
            if (cols.size >= 2) fillPaint.shader = gradientShader(rect, cols[0], cols[cols.size - 1], gAngle ?: 180f, cols)
            else fillPaint.color = fallback
        } else {
            fillPaint.color = parseHexColor(attrs.optString("color").ifBlank { null }, fallback)
        }

        // Shadows mirror indsin::resolveShadow (rin_indsin_paint.h): elevation= tokens, shadow= blur, shadowColor=, shadowY=.
        shadowOf(attrs, shadow)?.let { (blur, dy, color) -> fillPaint.setShadowLayer(blur, 0f, dy, color) }

        fraction(attrs.optString("bg_opacity"))?.let { k ->
            if (fillPaint.shader == null) fillPaint.alpha = (Color.alpha(fillPaint.color) * k.coerceIn(0f, 1f)).toInt()
        }
        canvas.drawRoundRect(rect, radius, radius, fillPaint)
        if (attrTruthy(attrs.optString("glass"))) { // Fx glass: تقريب للزجاج المُعتِم (لا blur خلفي في Canvas) — طبقة بيضاء شفافة + حدّ رفيع
            fillPaint.clearShadowLayer(); fillPaint.shader = null
            fillPaint.color = Color.argb(40, 255, 255, 255); canvas.drawRoundRect(rect, radius, radius, fillPaint)
            strokePaint.color = Color.argb(70, 255, 255, 255); strokePaint.strokeWidth = 1f
            canvas.drawRoundRect(RectF(rect.left + 0.5f, rect.top + 0.5f, rect.right - 0.5f, rect.bottom - 0.5f), radius, radius, strokePaint)
        }

        // border= / borderColor=: a real stroked edge, inset by half its own width so it's drawn
        // fully inside the box's bounds (matches the border-box inset the native layout already
        // reserved for children — see indsin::layoutSingleChildBox / layoutLinear).
        val borderWidthPx = attrs.optString("border").toFloatOrNull()
        if (borderWidthPx != null && borderWidthPx > 0f && rect.width() > 1f && rect.height() > 1f) {
            val strokeW = borderWidthPx
            strokePaint.color = parseHexColor(attrs.optString("borderColor").ifBlank { null }, borderColorFallback)
            strokePaint.strokeWidth = strokeW
            val inset = strokeW / 2f
            val strokeRect = RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset)
            val strokeRadius = max(0f, radius - inset)
            val style = attrs.optString("border_style")
            val oldEffect = strokePaint.pathEffect
            if (style == "dashed") strokePaint.pathEffect = android.graphics.DashPathEffect(floatArrayOf(max(6f, strokeW * 3f), max(4f, strokeW * 2f)), 0f)
            else if (style == "dotted") { strokePaint.strokeCap = Paint.Cap.ROUND; strokePaint.pathEffect = android.graphics.DashPathEffect(floatArrayOf(0.1f, strokeW * 2.2f), 0f) }
            canvas.drawRoundRect(strokeRect, strokeRadius, strokeRadius, strokePaint)
            strokePaint.pathEffect = oldEffect
            strokePaint.strokeCap = Paint.Cap.BUTT
        }
        drawBoxDecor(canvas, rect, attrs, radius, borderColorFallback)
    }

    /** One-sided borders, outline ring and decorative `pattern=` (mirrors indsin::applyBoxStyling's extras). */
    private fun drawBoxDecor(canvas: Canvas, rect: RectF, attrs: JSONObject, radius: Float, borderFallback: Int) {
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        val pat = attrs.optString("pattern")
        if (pat.isNotEmpty()) {
            val c = attrs.optString("pattern_color").takeIf { it.isNotBlank() }?.let { parseHexColor(it, Color.argb(90, 128, 128, 128)) } ?: Color.argb(90, 128, 128, 128)
            val sz = max(4f, attrs.optString("pattern_size").toFloatOrNull() ?: 12f)
            val inset = radius * 0.29f
            val r = RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset)
            fillPaint.color = c
            val save = canvas.save(); canvas.clipRect(r)
            when (pat) {
                "stripes" -> { var y = r.top; while (y < r.bottom) { canvas.drawRect(r.left, y, r.right, min(y + sz, r.bottom), fillPaint); y += sz * 2 } }
                "vstripes" -> { var x = r.left; while (x < r.right) { canvas.drawRect(x, r.top, min(x + sz, r.right), r.bottom, fillPaint); x += sz * 2 } }
                "grid" -> { var y = r.top; while (y < r.bottom) { canvas.drawRect(r.left, y, r.right, y + 1f, fillPaint); y += sz }
                            var x = r.left; while (x < r.right) { canvas.drawRect(x, r.top, x + 1f, r.bottom, fillPaint); x += sz } }
                "dots" -> { val d = max(2f, sz / 4f); var y = r.top + sz / 2; while (y < r.bottom) { var x = r.left + sz / 2; while (x < r.right) { canvas.drawCircle(x, y, d / 2, fillPaint); x += sz }; y += sz } }
                "checker" -> { var iy = 0; var y = r.top; while (y < r.bottom) { var ix = 0; var x = r.left; while (x < r.right) { if ((ix + iy) % 2 == 0) canvas.drawRect(x, y, min(x + sz, r.right), min(y + sz, r.bottom), fillPaint); x += sz; ix++ }; y += sz; iy++ } }
            }
            canvas.restoreToCount(save)
        }
        fun side(key: String): Pair<Float, Int>? {
            val raw = attrs.optString(key).trim()
            if (raw.isEmpty()) return null
            val sp = raw.indexOf(' ')
            val w = (if (sp < 0) raw else raw.substring(0, sp)).toFloatOrNull() ?: return null
            if (w <= 0f) return null
            val col = if (sp < 0) parseHexColor(attrs.optString("borderColor").ifBlank { null }, borderFallback) else parseHexColor(raw.substring(sp + 1).trim(), borderFallback)
            return w to col
        }
        side("border_top")?.let { (w, c) -> fillPaint.color = c; canvas.drawRect(rect.left, rect.top, rect.right, rect.top + w, fillPaint) }
        side("border_bottom")?.let { (w, c) -> fillPaint.color = c; canvas.drawRect(rect.left, rect.bottom - w, rect.right, rect.bottom, fillPaint) }
        side("border_left")?.let { (w, c) -> fillPaint.color = c; canvas.drawRect(rect.left, rect.top, rect.left + w, rect.bottom, fillPaint) }
        side("border_right")?.let { (w, c) -> fillPaint.color = c; canvas.drawRect(rect.right - w, rect.top, rect.right, rect.bottom, fillPaint) }
        val ow = attrs.optString("outline").toFloatOrNull()
        if (ow != null && ow > 0f) {
            val off = attrs.optString("outline_offset").toFloatOrNull() ?: 0f
            strokePaint.color = parseHexColor(attrs.optString("outline_color").ifBlank { null }, 0xFF6C5CE7.toInt())
            strokePaint.strokeWidth = ow
            val grow = off + ow / 2f
            val rr = RectF(rect.left - grow, rect.top - grow, rect.right + grow, rect.bottom + grow)
            val rad = if (radius > 0f) radius + grow else 0f
            canvas.drawRoundRect(rr, rad, rad, strokePaint)
        }
    }

    /**
     * Card: title=/subtitle=/value=/description= were parsed onto the node's attrs but never
     * painted anywhere -- there was no text-drawing call at all in the old Kind.CARD case (nor
     * in the native Dye rasterizer's own CARD handling in rin_indsin_paint.h, now fixed the same
     * way there), so a Card rendered as an empty colored box regardless of what the .rin source
     * gave it. Stacks a bold title, then an optional large value= (the stat-card idiom this
     * dashboard demo uses for Projects/Components/Runtime/Storage), then a muted
     * subtitle=/description= wrapped into whatever space is left — mirrors the native fix exactly.
     */
    private fun drawCardContent(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        val title = attrs.optString("title")
        val value = attrs.optString("value")
        val subtitle = attrs.optString("subtitle").ifBlank { attrs.optString("description") }
        if (title.isEmpty() && value.isEmpty() && subtitle.isEmpty()) return

        val pad = 14f
        val inner = RectF(rect.left + pad, rect.top + pad, rect.right - pad, rect.bottom - pad)
        if (inner.width() <= 0f || inner.height() <= 0f) return

        var cursorY = inner.top
        val titleSize = 15.0
        val valueSize = 22.0
        val subtitleSize = 13.0
        val mutedText = Color.argb(180, Color.red(defaultText), Color.green(defaultText), Color.blue(defaultText))

        if (title.isNotEmpty() && cursorY < inner.bottom) {
            val lineH = (titleSize * 1.4).toFloat()
            val titleAttrs = JSONObject(attrs.toString()).apply { put("size", titleSize) }
            drawText(canvas, RectF(inner.left, cursorY, inner.right, cursorY + lineH), titleAttrs, title,
                defaultText, boldHint = true, singleLine = true)
            cursorY += lineH + 4f
        }
        if (value.isNotEmpty() && cursorY < inner.bottom) {
            val lineH = (valueSize * 1.4).toFloat()
            val valueAttrs = JSONObject(attrs.toString()).apply { put("size", valueSize) }
            drawText(canvas, RectF(inner.left, cursorY, inner.right, cursorY + lineH), valueAttrs, value,
                defaultText, boldHint = true, singleLine = true)
            cursorY += lineH + 2f
        }
        if (subtitle.isNotEmpty() && cursorY < inner.bottom) {
            val subtitleAttrs = JSONObject(attrs.toString()).apply { put("size", subtitleSize) }
            drawText(canvas, RectF(inner.left, cursorY, inner.right, inner.bottom), subtitleAttrs, subtitle, mutedText)
        }
    }

    /**
     * Live-preview additions (see the Kind object's comment above for why these were missing).
     * Every one of these mirrors its native counterpart in rin_indsin_paint.h in spirit — same
     * shape, same fill-fraction math — not pixel-identical, exactly the same relationship
     * [drawBox]/[drawText] already have to indsin::paintBox()/paintText().
     */

    private val codeKeywords = setOf("if","else","elif","while","for","in","return","fn","function","let","var","const","warp","print","import",
        "class","true","false","nil","null","and","or","not","break","continue","def","end","then","do","switch","case","struct","enum","new",
        "try","catch","async","await","pub","use")

    /** CodeEditor: عمود أرقام أسطر + تلوين مبسّط (كلمات مفتاحية/نصوص/أرقام/تعليقات) — يطابق paintCode في المحرك. */
    private fun drawCodeHighlight(canvas: Canvas, rect: RectF, attrs: JSONObject, code: String) {
        val lang = attrs.optString("language").ifBlank { attrs.optString("lang") }
        val hashC = lang.isEmpty() || lang == "rin" || lang == "py" || lang == "python" || lang == "sh" || lang == "bash" || lang == "yaml"
        val slashC = !(lang == "py" || lang == "python" || lang == "sh" || lang == "bash" || lang == "yaml")
        val saved = textPaint.typeface
        textPaint.typeface = android.graphics.Typeface.MONOSPACE
        textPaint.textSize = 13f; textPaint.isFakeBoldText = false; textPaint.textAlign = Paint.Align.LEFT
        val adv = textPaint.measureText("M"); val lh = 18f; val gut = 30f
        fillPaint.shader = null; fillPaint.color = Color.argb(30, 255, 255, 255)
        canvas.drawRect(rect.left + 1f, rect.top + 1f, rect.left + gut, rect.bottom - 1f, fillPaint)
        canvas.save(); canvas.clipRect(rect)
        val numColor = defaultPlaceholder
        code.split("\n").forEachIndexed { li, line ->
            val base = rect.top + 6f + li * lh + 13f
            if (base - 13f > rect.bottom) return@forEachIndexed
            textPaint.color = numColor; textPaint.textAlign = Paint.Align.RIGHT
            canvas.drawText((li + 1).toString(), rect.left + gut - 6f, base, textPaint)
            textPaint.textAlign = Paint.Align.LEFT
            var i = 0
            while (i < line.length) {
                val st = i; val c = line[i]
                var color = defaultText
                when {
                    (slashC && line.startsWith("//", i)) || (hashC && c == '#') -> { i = line.length; color = defaultPlaceholder }
                    c == '"' || c == '\'' -> { i++; while (i < line.length && line[i] != c) { if (line[i] == '\\') i++; i++ }; if (i < line.length) i++; color = 0xFF2E9E5B.toInt() }
                    c.isDigit() -> { while (i < line.length && (line[i].isDigit() || line[i] == '.')) i++; color = 0xFFD4A72C.toInt() }
                    c.isLetter() || c == '_' -> { while (i < line.length && (line[i].isLetterOrDigit() || line[i] == '_')) i++
                        if (line.substring(st, i) in codeKeywords) color = defaultButton }
                    else -> i++
                }
                textPaint.color = color
                canvas.drawText(line, st, minOf(i, line.length), rect.left + gut + 6f + st * adv, base, textPaint)
            }
        }
        canvas.restore()
        textPaint.typeface = saved
    }

    /** Input/TextArea/Search/Select/File/Date/Time/CodeEditor: a bordered field box (paintField's
     * native look) with left-aligned value= text, or a dimmer placeholder= when value is empty.
     * [emptyPlaceholder] lets File supply "لم يتم اختيار ملف" as its own convention when the
     * author left placeholder= unset, matching docs/RIN_ELEMENTS.md's description of it. */
    private fun drawField(
        canvas: Canvas, rect: RectF, attrs: JSONObject,
        singleLine: Boolean, monospace: Boolean, emptyPlaceholder: String = "", kindType: String = ""
    ) {
        drawFieldBody(canvas, rect, attrs, singleLine, monospace, emptyPlaceholder, kindType)
        drawFieldCounter(canvas, rect, attrs, singleLine, monospace)
    }

    /** `maxlength=` + `counter=true` (default ON for TextArea, i.e. a multi-line non-code field; `counter=false` turns it off) -> "n/max"
     * right-aligned at the bottom edge, danger-red once n > max. Same rule as indsin::paintField() in rin_indsin_paint.h. */
    private fun drawFieldCounter(canvas: Canvas, rect: RectF, attrs: JSONObject, singleLine: Boolean, monospace: Boolean) {
        val maxLen = attrs.optString("maxlength").ifBlank { attrs.optString("maxLength") }.toDoubleOrNull() ?: return
        if (maxLen <= 0.0 || rect.width() <= 24f || rect.height() <= 24f) return
        val counter = attrs.optString("counter").lowercase()
        val show = if (!singleLine && !monospace) counter != "false" else (counter == "true" || counter == "1" || counter == "yes")
        if (!show) return
        val value = if (isEditingNode(rect)) editBuf.toString() else attrs.optString("value")
        val n = value.codePointCount(0, value.length)
        val savedTypeface = textPaint.typeface
        textPaint.typeface = android.graphics.Typeface.DEFAULT
        textPaint.isFakeBoldText = false
        textPaint.textSize = 11f
        textPaint.textAlign = Paint.Align.RIGHT
        textPaint.color = if (n > maxLen) 0xFFD14545.toInt() else defaultPlaceholder
        val cy = rect.bottom - 12f - (textPaint.ascent() + textPaint.descent()) / 2f
        canvas.drawText("$n/${maxLen.toLong()}", rect.right - 8f, cy, textPaint)
        textPaint.textAlign = Paint.Align.LEFT
        textPaint.typeface = savedTypeface
    }

    private fun drawFieldBody(
        canvas: Canvas, rect: RectF, attrs: JSONObject,
        singleLine: Boolean, monospace: Boolean, emptyPlaceholder: String = "", kindType: String = ""
    ) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        drawBox(canvas, rect, attrs, defaultFieldBg, defaultRadius = 8f)
        val err = attrs.optString("error")
        val fType = attrs.optString("type").lowercase().ifEmpty { kindType }.let { if (it == "phone") "tel" else it }
        val rawValue = attrs.optString("value")
        // نفس قواعد rin_indsin_validate.h: حدّ خطر تلقائي للقيم غير الصالحة (validate=false يعطّله)
        val autoInvalid = rawValue.isNotEmpty() && attrs.optString("validate") != "false" && when (fType) {
            "email" -> !Regex("^[^@\\s]+@[^@\\s]+\\.[^@\\s]{2,}$").matches(rawValue)
            "tel" -> rawValue.count { it.isDigit() } !in 7..15 || rawValue.withIndex().any { (i, ch) -> !(ch.isDigit() || ch in "()- " || (ch == '+' && i == 0)) }
            "date" -> !Regex("^\\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\\d|3[01])$").matches(rawValue)
            "time" -> !Regex("^([01]\\d|2[0-3]):[0-5]\\d(:[0-5]\\d)?$").matches(rawValue)
            "url" -> !Regex("^https?://\\S+\\.\\S+$", RegexOption.IGNORE_CASE).matches(rawValue)
            "number" -> rawValue.toDoubleOrNull().let { n ->
                n == null ||
                    (attrs.optString("min").toDoubleOrNull()?.let { n < it } ?: false) ||
                    (attrs.optString("max").toDoubleOrNull()?.let { n > it } ?: false)
            }
            else -> false
        }
        val hasError = (err.isNotEmpty() && err != "false" && err != "0") || autoInvalid
        strokePaint.color = when {
            hasError -> 0xFFD14545.toInt()
            attrs.optString("valid") == "true" -> 0xFF2E9E5B.toInt()
            else -> defaultFieldBorder
        }
        val editing = isEditingNode(rect)
        if (editing) strokePaint.color = defaultButton
        strokePaint.strokeWidth = if (hasError || editing) 2f else 1f
        canvas.drawRoundRect(rect, 8f, 8f, strokePaint)

        var value = if (editing) editBuf.toString() else attrs.optString("value")
        if (editing) {   // مؤشّر الكتابة عند موضع التحديد
            val sel = android.text.Selection.getSelectionEnd(editBuf).coerceIn(0, value.length)
            val shown = if (attrs.optString("secure") == "true" || fType == "password") "\u2022".repeat(value.length) else value
            val withCaret = shown.substring(0, sel) + "|" + shown.substring(sel)
            if (monospace) drawCodeHighlight(canvas, rect, attrs, withCaret)
            else drawText(canvas, rect, attrs, withCaret, defaultText, singleLine = singleLine)
            return
        }
        if (monospace && value.isNotEmpty()) { drawCodeHighlight(canvas, rect, attrs, value); return }
        if (value.isNotEmpty() && (attrs.optString("secure") == "true" || fType == "password") && attrs.optString("reveal") != "true")
            value = "\u2022".repeat(value.codePointCount(0, value.length))
        val placeholder = attrs.optString("placeholder").ifBlank { emptyPlaceholder }.ifBlank { if (fType == "date") "YYYY-MM-DD" else if (fType == "time") "HH:MM" else "" }
        if (value.isNotEmpty()) value = attrs.optString("prefix") + value + attrs.optString("suffix")
        val (text, color) = if (value.isNotEmpty()) value to defaultText else placeholder to defaultPlaceholder
        if (text.isEmpty()) return

        val savedTypeface = textPaint.typeface
        if (monospace) textPaint.typeface = android.graphics.Typeface.MONOSPACE
        try {
            drawText(canvas, rect, attrs, text, color, singleLine = singleLine)
        } finally {
            textPaint.typeface = savedTypeface
        }
    }

    /** Progress: a pill-shaped track with a filled portion sized by value=/min=/max= — matches
     * indsin::paintProgress()'s own track+fill (no thumb; that's what distinguishes it from Slider). */
    private fun drawProgress(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val radius = rect.height() / 2f
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = defaultTrack
        canvas.drawRoundRect(rect, radius, radius, fillPaint)

        val frac = progressFraction(attrs)
        if (frac > 0f) {
            fillPaint.color = resolved ?: defaultButton
            canvas.drawRoundRect(RectF(rect.left, rect.top, rect.left + rect.width() * frac, rect.bottom), radius, radius, fillPaint)
        }
    }

    /** Slider: Progress's own track+fill, plus a round thumb drawn at the current value's
     * position so it reads as draggable — matches indsin::paintSlider() in rin_indsin_paint.h. */
    private fun drawSlider(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        drawProgress(canvas, rect, attrs, resolved)
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val frac = progressFraction(attrs)
        val thumbSize = min(rect.height() * 1.6f, rect.height() + 6f)
        val cx = rect.left + rect.width() * frac
        val cy = rect.top + rect.height() / 2f
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = resolved ?: defaultButton
        canvas.drawCircle(cx, cy, thumbSize / 2f, fillPaint)
    }

    private fun progressFraction(attrs: JSONObject): Float {
        val minV = attrs.optString("min").toFloatOrNull() ?: 0f
        val maxV = attrs.optString("max").toFloatOrNull() ?: 100f
        // coerceIn(minV, maxV) throws IllegalArgumentException when min > max (or NaN) -> crash in onDraw.
        if (!(maxV > minV) || minV.isInfinite() || maxV.isInfinite()) return 0f
        val raw = attrs.optString("value").toFloatOrNull() ?: minV
        val value = if (raw.isNaN()) minV else raw.coerceIn(minV, maxV)
        return (value - minV) / (maxV - minV)
    }

    // ---- UI/UX Library Expansion --------------------------------------------------------------
    // Same relationship to indsin::paintRating()/paintSpinner()/paintDonutChart()/paintStepItem()/
    // paintTimelineItem() (rin_indsin_paint.h) every other draw* function here already has to its
    // native counterpart: same shape, same math, not pixel-identical. Spinner and DonutChart are
    // the two that actually needed Android's real Canvas.drawArc() -- the fix for the "Dye has no
    // arc primitive" limitation the native engine's own paintSpinner()/paintDonutChart() comments
    // document; this renderer was never bound by that limitation since it never went through Dye.

    /** Rating: `max=` equal-width star glyphs ("★"/"☆" via Canvas.drawText, same technique
     * drawIcon already uses for glyph-based icons), filled up to `value=`. Read-only, matching
     * indsin::paintRating()'s own fixed-amber-fill convention (not tone=/theme-driven). */
    private fun drawRating(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val maxStars = max(1, attrs.optString("max").toIntOrNull() ?: 5)
        val value = (attrs.optString("value").toFloatOrNull() ?: 0f).coerceIn(0f, maxStars.toFloat())
        val starW = rect.width() / maxStars
        val filledColor = Color.rgb(245, 176, 65)
        textPaint.textAlign = Paint.Align.CENTER
        textPaint.textSize = rect.height() * 0.9f
        textPaint.isFakeBoldText = false
        textPaint.typeface = android.graphics.Typeface.DEFAULT
        for (i in 0 until maxStars) {
            val filled = (i + 1) <= Math.round(value)
            textPaint.color = if (filled) filledColor else defaultDivider
            val cx = rect.left + starW * i + starW / 2f
            val cy = rect.top + rect.height() / 2f - (textPaint.ascent() + textPaint.descent()) / 2f
            canvas.drawText(if (filled) "★" else "☆", cx, cy, textPaint)
        }
        textPaint.textAlign = Paint.Align.LEFT
    }

    /** ~30fps rotation phase driving [drawSpinner]'s active sweep -- only ticks while a Spinner is
     * actually present in the current [fabric] (checked once per tick, and once in [setFabric]),
     * so a screen with no Spinner never wastes a frame here. */
    private var spinnerPhaseDeg = 0f
    private val spinnerTicker = object : Runnable {
        override fun run() {
            spinnerPhaseDeg = (spinnerPhaseDeg + 6f) % 360f
            invalidate()
            if (fabric?.let { containsKind(it, Kind.SPINNER) } == true) {
                mainHandler.postDelayed(this, 33)
            }
        }
    }
    private fun containsKind(node: JSONObject, kind: String): Boolean {
        if (node.optString("kind") == kind) return true
        val children = node.optJSONArray("children") ?: return false
        for (i in 0 until children.length()) {
            if (containsKind(children.optJSONObject(i) ?: continue, kind)) return true
        }
        return false
    }

    /** Spinner: a real ring via Canvas.drawArc — a faint full-circle track, then a shorter
     * tone-colored sweep that actually rotates (see [spinnerTicker]), unlike the native
     * paintSpinner()'s single static frame. */
    private fun drawSpinner(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val thickness = max(2f, rect.width() * 0.12f)
        val inset = thickness / 2f
        val ring = RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset)
        val savedCap = strokePaint.strokeCap
        strokePaint.strokeCap = Paint.Cap.ROUND
        strokePaint.strokeWidth = thickness
        strokePaint.color = defaultTrack
        canvas.drawArc(ring, 0f, 360f, false, strokePaint)
        strokePaint.color = resolved ?: defaultButton
        canvas.drawArc(ring, spinnerPhaseDeg - 90f, 270f, false, strokePaint)
        strokePaint.strokeCap = savedCap
        strokePaint.strokeWidth = 1.2f
    }

    /** DonutChart: `data="Label:Value,Label2:Value2,..."` -> one real stroked arc segment per
     * entry via Canvas.drawArc, sweep proportional to that entry's share of the total --
     * `colors="#..,#.."` assigns colors by position, else cycles a fixed palette (mirrors
     * indsin::paintDonutChart()'s own kPalette). `centerLabel=` (or the running total) is drawn
     * in the hole. */
    private fun drawDonutChart(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val palette = intArrayOf(
            Color.rgb(124, 92, 255), Color.rgb(34, 200, 142), Color.rgb(232, 178, 61),
            Color.rgb(241, 76, 76), Color.rgb(95, 211, 255), Color.rgb(145, 152, 163)
        )
        val segments = attrs.optString("data").split(',').mapNotNull { entry ->
            val parts = entry.split(':')
            if (parts.size != 2) return@mapNotNull null
            val v = parts[1].trim().toDoubleOrNull() ?: return@mapNotNull null
            if (v <= 0.0) null else parts[0].trim() to v
        }
        val thickness = max(4f, rect.width() * 0.22f)
        val inset = thickness / 2f
        val ring = RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset)
        val savedCap = strokePaint.strokeCap
        strokePaint.strokeCap = Paint.Cap.BUTT
        strokePaint.strokeWidth = thickness
        val total = segments.sumOf { it.second }
        if (total <= 0.0) {
            strokePaint.color = defaultTrack
            canvas.drawArc(ring, 0f, 360f, false, strokePaint)
        } else {
            val colorsAttr = attrs.optString("colors").split(',').map { it.trim() }.filter { it.isNotEmpty() }
            var cursor = -90f
            segments.forEachIndexed { i, (_, value) ->
                val sweep = (value / total * 360.0).toFloat()
                strokePaint.color = colorsAttr.getOrNull(i)?.let { parseHexColor(it, palette[i % 6]) } ?: palette[i % 6]
                canvas.drawArc(ring, cursor, sweep, false, strokePaint)
                cursor += sweep
            }
        }
        strokePaint.strokeCap = savedCap
        strokePaint.strokeWidth = 1.2f

        val center = attrs.optString("centerLabel").ifBlank { if (total > 0.0) Math.round(total).toString() else "" }
        if (center.isNotEmpty()) {
            textPaint.textAlign = Paint.Align.CENTER
            textPaint.color = defaultText
            textPaint.textSize = rect.height() * 0.16f
            textPaint.isFakeBoldText = true
            textPaint.typeface = android.graphics.Typeface.DEFAULT
            val cy = rect.centerY() - (textPaint.ascent() + textPaint.descent()) / 2f
            canvas.drawText(center, rect.centerX(), cy, textPaint)
            textPaint.isFakeBoldText = false
            textPaint.textAlign = Paint.Align.LEFT
        }
    }

    /** `data="3,5,4"` or `data="label:value,..."` (same convention as DonutChart) -> labels + values; a non-numeric value counts as 0. */
    private fun parseChartSeries(raw: String): Pair<List<String>, List<Double>> {
        val labels = ArrayList<String>()
        val vals = ArrayList<Double>()
        // data={[3,5,4]} / ["a:1","b:2"] (array syntax) -> strip brackets and quotes first, like indsin::parseSeries().
        for (entry in raw.filterNot { it == '[' || it == ']' || it == '"' || it == '\'' }.split(',')) {
            val t = entry.trim()
            if (t.isEmpty()) continue
            val colon = t.indexOf(':')
            if (colon < 0) {
                labels.add("")
                vals.add(t.toDoubleOrNull() ?: 0.0)
            } else {
                labels.add(t.substring(0, colon).trim())
                vals.add(t.substring(colon + 1).trim().toDoubleOrNull() ?: 0.0)
            }
        }
        return labels to vals
    }

    /** Sparkline: a real anti-aliased polyline over a faint area (the native raster painter has no line primitive and fakes it with
     * 1px columns -- same data/range/padding maths as indsin::paintSparkline(), smoother on a Canvas). Fewer than two points = a flat 2px line. */
    private fun drawSparkline(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        val vals = parseChartSeries(attrs.optString("data")).second
        if (vals.isEmpty()) return
        val color = resolved ?: defaultButton
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        if (vals.size < 2 || rect.width() < 2f || rect.height() < 2f) {
            fillPaint.color = color
            canvas.drawRect(rect.left, rect.centerY() - 1f, rect.right, rect.centerY() + 1f, fillPaint)
            return
        }
        val mn = vals.minOrNull() ?: 0.0
        val mx = vals.maxOrNull() ?: 0.0
        val range = if (mx - mn > 0.0) mx - mn else 1.0
        val pad = 2f
        val n = vals.size
        val xs = FloatArray(n) { i -> rect.left + rect.width() * i / (n - 1) }
        val ys = FloatArray(n) { i -> rect.top + pad + (rect.height() - 2f * pad) * (1.0 - (vals[i] - mn) / range).toFloat() }
        val line = android.graphics.Path()
        val area = android.graphics.Path()
        area.moveTo(xs[0], rect.bottom)
        for (i in 0 until n) {
            if (i == 0) line.moveTo(xs[i], ys[i]) else line.lineTo(xs[i], ys[i])
            area.lineTo(xs[i], ys[i])
        }
        area.lineTo(xs[n - 1], rect.bottom)
        area.close()
        fillPaint.color = (color and 0x00FFFFFF) or (45 shl 24)
        canvas.drawPath(area, fillPaint)
        val savedCap = strokePaint.strokeCap
        val savedJoin = strokePaint.strokeJoin
        strokePaint.strokeCap = Paint.Cap.ROUND
        strokePaint.strokeJoin = Paint.Join.ROUND
        strokePaint.strokeWidth = 2f
        strokePaint.color = color
        canvas.drawPath(line, strokePaint)
        strokePaint.strokeCap = savedCap
        strokePaint.strokeJoin = savedJoin
        strokePaint.strokeWidth = 1.2f
    }

    /** BarChart: equal-width rounded bars scaled to the largest value, labels under the bars, `values="true"` prints each value above its
     * bar, `colors="#..,#.."` by position else the shared palette (mirrors indsin::paintBarChart()). */
    private fun drawBarChart(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val (parsedLabels, vals) = parseChartSeries(attrs.optString("data"))
        if (vals.isEmpty()) return
        // labels="Mon,Tue,.." by position when data carries no "label:value" pairs (View.BarChart convention).
        val positional = attrs.optString("labels").filterNot { it == '[' || it == ']' || it == '"' || it == '\'' }.split(',').map { it.trim() }
        val labels = parsedLabels.mapIndexed { i, l -> if (l.isEmpty()) positional.getOrNull(i).orEmpty() else l }
        val palette = intArrayOf(
            Color.rgb(124, 92, 255), Color.rgb(34, 200, 142), Color.rgb(232, 178, 61),
            Color.rgb(241, 76, 76), Color.rgb(95, 211, 255), Color.rgb(145, 152, 163)
        )
        val anyLabel = labels.any { it.isNotEmpty() }
        val showValues = attrs.optString("values") == "true"
        val labelH = if (anyLabel) 16f else 0f
        val topPad = if (showValues) 16f else 0f
        val plotH = max(2f, rect.height() - labelH - topPad)
        var maxV = vals.maxOrNull() ?: 1.0
        if (maxV <= 0.0) maxV = 1.0
        val cellW = rect.width() / vals.size
        val barW = cellW * 0.7f
        val colors = attrs.optString("colors").split(',').map { it.trim() }.filter { it.isNotEmpty() }
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        textPaint.textAlign = Paint.Align.CENTER
        textPaint.typeface = android.graphics.Typeface.DEFAULT
        textPaint.isFakeBoldText = false
        textPaint.textSize = 11f
        val fm = (textPaint.ascent() + textPaint.descent()) / 2f
        for (i in vals.indices) {
            val h = max(0f, (vals[i] / maxV * plotH).toFloat())
            val left = rect.left + i * cellW + (cellW - barW) / 2f
            val top = rect.top + topPad + (plotH - h)
            if (h > 0f) {
                fillPaint.color = colors.getOrNull(i)?.let { parseHexColor(it, palette[i % 6]) } ?: palette[i % 6]
                val r = min(4f, barW / 2f)
                canvas.drawRoundRect(RectF(left, top, left + barW, top + h), r, r, fillPaint)
            }
            val cx = rect.left + i * cellW + cellW / 2f
            if (showValues) {
                textPaint.color = defaultText
                canvas.drawText(Math.round(vals[i]).toString(), cx, (top - 8f) - fm, textPaint)
            }
            if (anyLabel && labels[i].isNotEmpty()) {
                textPaint.color = defaultPlaceholder
                canvas.drawText(labels[i], cx, (rect.bottom - labelH / 2f) - fm, textPaint)
            }
        }
        textPaint.textAlign = Paint.Align.LEFT
    }

    /** ProgressRing: full track + a progress arc from 12 o'clock (`value=` 0..100), centered `label=` or "N%"; always a circle even when the
     * parent stretches the box (mirrors indsin::paintProgressRing()). */
    private fun drawProgressRing(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val raw = attrs.optDouble("value", 0.0)
        val pct = (if (raw.isNaN()) 0.0 else raw).coerceIn(0.0, 100.0)
        val side = min(rect.width(), rect.height())
        val thickness = max(4f, side * 0.11f)
        val ring = RectF(rect.left + thickness / 2f, rect.top + thickness / 2f, rect.left + side - thickness / 2f, rect.top + side - thickness / 2f)
        val savedCap = strokePaint.strokeCap
        strokePaint.strokeCap = Paint.Cap.BUTT
        strokePaint.strokeWidth = thickness
        strokePaint.color = defaultTrack
        canvas.drawArc(ring, 0f, 360f, false, strokePaint)
        if (pct > 0.0) {
            strokePaint.color = resolved ?: defaultButton
            canvas.drawArc(ring, -90f, (pct * 3.6).toFloat(), false, strokePaint)
        }
        strokePaint.strokeCap = savedCap
        strokePaint.strokeWidth = 1.2f
        val center = attrs.optString("label").ifBlank { "${Math.round(pct)}%" }
        textPaint.textAlign = Paint.Align.CENTER
        textPaint.color = defaultText
        textPaint.textSize = max(10f, side * 0.2f)
        textPaint.isFakeBoldText = true
        textPaint.typeface = android.graphics.Typeface.DEFAULT
        val cy = rect.top + side / 2f - (textPaint.ascent() + textPaint.descent()) / 2f
        canvas.drawText(center, rect.left + side / 2f, cy, textPaint)
        textPaint.isFakeBoldText = false
        textPaint.textAlign = Paint.Align.LEFT
    }

    /** StepItem: circular marker (state=/index= injected natively by applyStepsConveniences() in
     * rin_indsin_components_ext.h) above its label= -- "done" fills solid with a checkmark,
     * "active" is a thicker outlined ring with its step number, "upcoming" a muted thin ring. */
    private fun drawStepItem(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val state = attrs.optString("state").ifBlank { "upcoming" }
        val circle = min(attrs.optString("markerSize").toFloatOrNull() ?: 28f, min(rect.width(), rect.height()))
        val marker = RectF(rect.left + (rect.width() - circle) / 2f, rect.top, rect.left + (rect.width() - circle) / 2f + circle, rect.top + circle)
        val tone = toneColor(attrs.optString("tone").ifBlank { "primary" })
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        textPaint.textAlign = Paint.Align.CENTER
        textPaint.typeface = android.graphics.Typeface.DEFAULT
        textPaint.isFakeBoldText = false
        textPaint.textSize = circle * 0.42f
        val textY = marker.centerY() - (textPaint.ascent() + textPaint.descent()) / 2f
        when (state) {
            "done" -> {
                fillPaint.color = tone
                canvas.drawOval(marker, fillPaint)
                textPaint.color = Color.WHITE
                canvas.drawText("✓", marker.centerX(), textY, textPaint)
            }
            "active" -> {
                fillPaint.color = defaultCard
                canvas.drawOval(marker, fillPaint)
                strokePaint.color = tone; strokePaint.strokeWidth = 2.5f
                canvas.drawOval(marker, strokePaint)
                strokePaint.strokeWidth = 1.2f
                textPaint.color = tone
                canvas.drawText(attrs.optString("index"), marker.centerX(), textY, textPaint)
            }
            else -> {
                fillPaint.color = defaultCard
                canvas.drawOval(marker, fillPaint)
                strokePaint.color = defaultDivider; strokePaint.strokeWidth = 1.5f
                canvas.drawOval(marker, strokePaint)
                strokePaint.strokeWidth = 1.2f
                textPaint.color = defaultPlaceholder
                canvas.drawText(attrs.optString("index"), marker.centerX(), textY, textPaint)
            }
        }
        textPaint.textAlign = Paint.Align.LEFT
        val labelRect = RectF(rect.left, marker.bottom + 4f, rect.right, rect.bottom)
        drawText(canvas, labelRect, attrs, attrs.optString("label"), if (state == "upcoming") defaultPlaceholder else defaultText, centered = true, singleLine = true)
    }

    /** TimelineItem: a small filled dot at the left edge, then date=/title=/desc= stacked to its
     * right -- an attribute-driven leaf, same shape as [drawStepItem] above. */
    private fun drawTimelineItem(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val dot = 12f
        val tone = toneColor(attrs.optString("tone").ifBlank { "primary" })
        fillPaint.shader = null; fillPaint.clearShadowLayer(); fillPaint.color = tone
        canvas.drawOval(RectF(rect.left, rect.top + 2f, rect.left + dot, rect.top + 2f + dot), fillPaint)

        val textX = rect.left + dot + 12f
        val fontSize = resolveFontSize(attrs, 14f)
        val lineH = fontSize * 1.35f
        var y = rect.top
        val date = attrs.optString("date")
        if (date.isNotEmpty()) {
            drawText(canvas, RectF(textX, y, rect.right, y + lineH), attrs, date, defaultPlaceholder, singleLine = true)
            y += lineH
        }
        drawText(canvas, RectF(textX, y, rect.right, y + lineH), attrs, attrs.optString("title"), defaultText, singleLine = true)
        y += lineH
        val desc = attrs.optString("desc")
        if (desc.isNotEmpty()) drawText(canvas, RectF(textX, y, rect.right, y + lineH), attrs, desc, defaultPlaceholder, singleLine = true)
    }

    /** Checkbox: a bordered square that fills solid with a tick mark when checked="true" —
     * matches the native filled-square look (as opposed to Radio's ring+dot below). */
    private fun drawCheckbox(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val checked = attrs.optString("checked") == "true"
        val radius = attrs.optString("radius").toFloatOrNull() ?: 4f
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = defaultFieldBg
        canvas.drawRoundRect(rect, radius, radius, fillPaint)
        strokePaint.color = if (checked) (resolved ?: defaultButton) else defaultFieldBorder
        strokePaint.strokeWidth = if (checked) 2f else 1.5f
        canvas.drawRoundRect(rect, radius, radius, strokePaint)
        if (checked) {
            fillPaint.color = resolved ?: defaultButton
            val inset = min(rect.width(), rect.height()) * 0.22f
            canvas.drawRoundRect(RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset), radius / 2f, radius / 2f, fillPaint)
            // simple tick
            strokePaint.color = Color.WHITE
            strokePaint.strokeWidth = max(1.5f, min(rect.width(), rect.height()) * 0.12f)
            val path = android.graphics.Path()
            path.moveTo(rect.left + rect.width() * 0.26f, rect.top + rect.height() * 0.52f)
            path.lineTo(rect.left + rect.width() * 0.44f, rect.top + rect.height() * 0.72f)
            path.lineTo(rect.left + rect.width() * 0.76f, rect.top + rect.height() * 0.30f)
            canvas.drawPath(path, strokePaint)
        }
    }

    /** Radio: same box Checkbox uses, drawn as a ring with a filled center dot when checked —
     * matches indsin::paintRadio() (never a filled square, unlike Checkbox above). */
    private fun drawRadio(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val checked = attrs.optString("checked") == "true"
        val radius = min(rect.width(), rect.height()) / 2f
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = defaultFieldBg
        canvas.drawRoundRect(rect, radius, radius, fillPaint)
        strokePaint.color = if (checked) (resolved ?: defaultButton) else defaultFieldBorder
        strokePaint.strokeWidth = if (checked) 2f else 1.5f
        canvas.drawRoundRect(rect, radius, radius, strokePaint)
        if (checked) {
            fillPaint.color = resolved ?: defaultButton
            val inset = max(4f, min(rect.width(), rect.height()) * 0.28f)
            canvas.drawRoundRect(RectF(rect.left + inset, rect.top + inset, rect.right - inset, rect.bottom - inset),
                (min(rect.width(), rect.height()) - inset * 2f) / 2f, (min(rect.width(), rect.height()) - inset * 2f) / 2f, fillPaint)
        }
    }

    /** Switch: a pill track (tinted when on=true) with a circular knob at the corresponding end —
     * matches the native toggle look. */
    private fun drawSwitch(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val on = attrs.optString("checked") == "true"
        val radius = rect.height() / 2f
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = if (on) (resolved ?: defaultButton) else defaultTrack
        canvas.drawRoundRect(rect, radius, radius, fillPaint)

        val knobRadius = rect.height() / 2f - 3f
        val knobCx = if (on) rect.right - radius else rect.left + radius
        fillPaint.color = Color.WHITE
        canvas.drawCircle(knobCx, rect.top + radius, knobRadius, fillPaint)
    }

    /** Avatar: a circular image (reusing the same decode/cache path Image already has) when
     * src= is set, else a tinted circle with the first letter of label=/name= as initials. */
    private fun drawAvatar(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val src = attrs.optString("src")
        val bmp = if (src.isNotBlank()) loadBitmapForRect(src, rect.width().toInt(), rect.height().toInt()) else null
        val radius = min(rect.width(), rect.height()) / 2f
        if (bmp != null) {
            canvas.save()
            val clip = android.graphics.Path().apply { addCircle(rect.centerX(), rect.centerY(), radius, android.graphics.Path.Direction.CW) }
            canvas.clipPath(clip)
            val bw = bmp.width.toFloat(); val bh = bmp.height.toFloat()
            val scale = max(rect.width() / bw, rect.height() / bh)
            val dw = bw * scale; val dh = bh * scale
            canvas.drawBitmap(bmp, null, RectF(rect.centerX() - dw / 2f, rect.centerY() - dh / 2f, rect.centerX() + dw / 2f, rect.centerY() + dh / 2f), bitmapPaint)
            canvas.restore()
            return
        }
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = resolved ?: defaultButton
        canvas.drawCircle(rect.centerX(), rect.centerY(), radius, fillPaint)
        // initials="AB" (what the native painter draws) wins; otherwise the first letter of label=/name=.
        val initial = attrs.optString("initials").trim().ifEmpty {
            (attrs.optString("label").ifBlank { attrs.optString("name") }).trim().firstOrNull()?.uppercaseChar()?.toString() ?: ""
        }
        if (initial.isNotEmpty()) drawText(canvas, rect, attrs, initial, Color.WHITE, centered = true, boldHint = true, singleLine = true)
    }

    /** TabItem: its label, underlined/tinted when selected="true" — Tabs itself (the row
     * container) draws nothing beyond its children, same as Kind.TABS above. */
    private fun drawTabItem(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val selected = attrs.optString("selected") == "true"
        drawText(canvas, rect, attrs, attrs.optString("label").ifBlank { attrs.optString("text") },
            if (selected) defaultButton else defaultText, centered = true, boldHint = selected, singleLine = true)
        if (selected) {
            strokePaint.color = defaultButton
            strokePaint.strokeWidth = 2f
            canvas.drawLine(rect.left, rect.bottom - 1f, rect.right, rect.bottom - 1f, strokePaint)
        }
    }

    /**
     * Link concepts (docs/link.md): plain link-toned text, underlined by default like any real
     * hyperlink (`underline="false"` turns that off — e.g. for a Link used as a plain nav item),
     * and switched to a muted [defaultVisitedLink] tone when `visited="true"` so a user can tell
     * an already-followed link apart from a fresh one, same convention the web uses. Behavior
     * (where it navigates/opens) is a separate concept — see `href`/`onOpenUrl`/`onNavigate`.
     */
    private fun drawLink(canvas: Canvas, rect: RectF, attrs: JSONObject, resolved: Int?) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val visited = attrs.optString("visited") == "true"
        val color = resolved ?: (if (visited) defaultVisitedLink else defaultLink)
        val text = attrs.optString("text")
        drawText(canvas, rect, attrs, text, color)
        val underline = attrs.optString("underline").ifBlank { "true" } == "true"
        if (underline && text.isNotEmpty()) {
            val sizeSp = resolveFontSize(attrs, 14f)
            textPaint.textSize = sizeSp
            val hPad = 4f
            val textWidth = min(rect.width() - hPad * 2f, textPaint.measureText(text))
            if (textWidth > 0f) {
                val baseline = rect.top + rect.height() / 2f - (textPaint.descent() + textPaint.ascent()) / 2f
                val underlineY = baseline + textPaint.descent() * 0.9f
                strokePaint.color = color
                strokePaint.strokeWidth = max(1f, sizeSp / 14f)
                canvas.drawLine(rect.left + hPad, underlineY, rect.left + hPad + textWidth, underlineY, strokePaint)
            }
        }
    }

    /** Icon/IconButton: no glyph atlas on this preview surface (real icon rendering is a
     * host-app/runtime concern, same relationship Image's real bitmap decode has to a raw
     * placeholder) — draws the first letter of name= as a plain-text stand-in so an icon still
     * reads as "something is here" rather than an empty box. */
    private val iconPathCache = HashMap<String, android.graphics.Path?>()

    /** The vector (24x24, stroke 2) path for an icon name: direct hit in IndsinIconData.paths, else through its alias. Cached; null = none. */
    private fun iconVectorPath(name: String): android.graphics.Path? {
        val key = if (IndsinIconData.paths.containsKey(name)) name else IndsinIconData.aliases[name] ?: return null
        if (iconPathCache.containsKey(key)) return iconPathCache[key]
        val parsed = try {
            IndsinIconData.paths[key]?.let { androidx.core.graphics.PathParser.createPathFromPathData(it) }
        } catch (_: Throwable) { null }
        iconPathCache[key] = parsed
        return parsed
    }

    /** Icon/IconButton: `icon=` (what the native engine uses; the older `name=` still works) -> a real stroked vector path from the
     * engine's own 187-icon table (`vector=false` forces the typographic glyph, `stroke=` sets the line width in 24-grid units),
     * else the engine's glyph, else "?" for an unknown `icon=` exactly like indsin::IconRegistry::resolve(). */
    private fun drawIcon(canvas: Canvas, rect: RectF, attrs: JSONObject, fallbackColor: Int) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val viaIcon = attrs.optString("icon").trim()
        val name = viaIcon.ifEmpty { attrs.optString("name").trim() }
        val path = if (name.isNotEmpty() && !attrs.optString("vector").equals("false", ignoreCase = true)) iconVectorPath(name) else null
        if (path != null) {
            val size = min(rect.width(), rect.height())
            val scale = size / 24f
            val strokeUnits = (attrs.optString("stroke").toFloatOrNull() ?: 2f).coerceIn(0.25f, 6f)
            val savedCap = strokePaint.strokeCap
            val savedJoin = strokePaint.strokeJoin
            strokePaint.strokeCap = Paint.Cap.ROUND
            strokePaint.strokeJoin = Paint.Join.ROUND
            strokePaint.strokeWidth = strokeUnits
            strokePaint.color = parseHexColor(attrs.optString("color").ifBlank { null }, fallbackColor)
            canvas.save()
            canvas.translate(rect.left + (rect.width() - size) / 2f, rect.top + (rect.height() - size) / 2f)
            canvas.scale(scale, scale)
            canvas.drawPath(path, strokePaint)
            canvas.restore()
            strokePaint.strokeCap = savedCap
            strokePaint.strokeJoin = savedJoin
            strokePaint.strokeWidth = 1.2f
            return
        }
        val glyph = when {
            name.isEmpty() -> "\u2022"
            else -> IndsinIconData.glyphs[name] ?: IndsinIconData.aliases[name]?.let { IndsinIconData.glyphs[it] }
                ?: if (viaIcon.isNotEmpty()) "?" else name.first().uppercaseChar().toString()
        }
        drawText(canvas, rect, attrs, glyph, fallbackColor, centered = true, boldHint = true, singleLine = true)
    }

    /**
     * Greedy word-wrap using REAL measured glyph widths (mirrors `indsin::wrapText` in
     * rin_indsin_layout.h, which only has a rough per-codepoint estimate to size the box before
     * paint). Matching algorithms means the line count — and therefore the box height the native
     * layout already committed to — lines up with what actually gets drawn here.
     */
    private fun wrapLines(text: String, paint: TextPaint, maxWidth: Float): List<String> {
        if (text.isEmpty()) return listOf("")
        if (maxWidth <= 0f) return listOf(text)
        val words = text.split(" ").filter { it.isNotEmpty() }
        if (words.isEmpty()) return listOf("")
        val lines = mutableListOf<String>()
        var line = ""
        for (w in words) {
            val candidate = if (line.isEmpty()) w else "$line $w"
            line = if (line.isEmpty() || paint.measureText(candidate) <= maxWidth) candidate
            else { lines.add(line); w }
        }
        if (line.isNotEmpty() || lines.isEmpty()) lines.add(line)
        return lines
    }

    /** Font concept: `font_local="fonts/MyFont.ttf"` resolves from the project, while
     * `font_url="https://.../MyFont.ttf"` downloads once into app cache and is reused offline.
     * `font="sans|serif|mono"` remains the lightweight built-in fallback. */
    private fun resolveTypeface(attrs: JSONObject): android.graphics.Typeface {
        val local = attrs.optString("font_local").trim()
        if (local.isNotBlank()) {
            val file = resolveProjectFile(local)
            if (file?.isFile == true) {
                try { return android.graphics.Typeface.createFromFile(file) } catch (_: Throwable) { }
            }
        }
        val url = attrs.optString("font_url").trim()
        if (url.isNotBlank() && isRemoteUrl(url)) {
            remoteFontCache[url]?.let { return it }
            requestRemoteFont(url)
        }
        return when (attrs.optString("font").lowercase()) {
            "serif" -> android.graphics.Typeface.SERIF
            "mono", "monospace" -> android.graphics.Typeface.MONOSPACE
            else -> android.graphics.Typeface.DEFAULT
        }
    }

    private fun resolveProjectFile(path: String): java.io.File? {
        val stripped = path.removePrefix("file://")
        val direct = java.io.File(stripped)
        if (direct.isAbsolute) return direct.takeIf { it.isFile }
        val base = RinEngine.currentBaseDir()
        if (base.isBlank()) return null
        return java.io.File(base, stripped).takeIf { it.isFile }
    }

    private fun requestRemoteFont(url: String) {
        if (!pendingFontUrls.add(url)) return
        Thread {
            try {
                val dir = java.io.File(context.cacheDir, "rin_fonts").apply { mkdirs() }
                val target = java.io.File(dir, "font_${url.hashCode().toUInt().toString(16)}.bin")
                if (!target.isFile) {
                    val connection = java.net.URL(url).openConnection().apply {
                        connectTimeout = 10000
                        readTimeout = 15000
                        useCaches = true
                    }
                    connection.getInputStream().use { input ->
                        java.io.FileOutputStream(target).use { output -> input.copyTo(output) }
                    }
                }
                val tf = android.graphics.Typeface.createFromFile(target)
                remoteFontCache[url] = tf
                mainHandler.post { invalidate() }
            } catch (_: Throwable) {
                // Keep the built-in font if the remote resource is unavailable.
            } finally {
                pendingFontUrls.remove(url)
            }
        }.start()
    }

    /** `size=` as a number ("14", "14px", "14sp") or a typography token -- same table as indsin::resolveTypographyToken() (rin_indsin_tokens.h). */
    private fun resolveFontSize(attrs: JSONObject, def: Float): Float {
        val raw = attrs.optString("size").trim().lowercase()
        if (raw.isEmpty()) return def
        raw.removeSuffix("px").removeSuffix("sp").trim().toFloatOrNull()?.let { return it }
        return when (raw) {
            "caption" -> 12f; "body" -> 14f; "label" -> 13f; "subtitle" -> 16f; "title" -> 20f; "heading" -> 28f; "code" -> 13f
            else -> def
        }
    }

    /** Bold when `bold=true`, a numeric `weight=`/`fontWeight=` >= 600, a bold-ish weight name, or a token whose preset is semibold/bold
     * (title, heading) -- the engine's own rule (`if (t.weight >= 600) d.bold = true`). */
    private fun resolveBold(attrs: JSONObject): Boolean {
        if (attrs.optString("bold").equals("true", ignoreCase = true)) return true
        val w = attrs.optString("weight").ifBlank { attrs.optString("fontWeight") }.trim().lowercase()
        if (w.isNotEmpty()) {
            w.toIntOrNull()?.let { return it >= 600 }
            return w == "bold" || w == "semibold" || w == "extrabold" || w == "black" || w == "heavy"
        }
        return when (attrs.optString("size").trim().lowercase()) { "title", "heading" -> true; else -> false }
    }

    private fun drawText(
        canvas: Canvas, rect: RectF, attrs: JSONObject, textIn: String,
        fallbackColor: Int, centered: Boolean = false, boldHint: Boolean = false, singleLine: Boolean = false
    ) {
        val text = fxTransformText(textIn, attrs)
        if (text.isEmpty() || rect.width() <= 0f || rect.height() <= 0f) return
        val sizeSp = resolveFontSize(attrs, 14f)
        textPaint.color = parseHexColor(attrs.optString("color").ifBlank { null }, fallbackColor)
        textPaint.textSize = sizeSp
        textPaint.isFakeBoldText = boldHint || resolveBold(attrs)
        val fxActive = fxApplyTextStyle(rect, attrs, sizeSp)
        // textAlign= / text_align= (left|start|center|right|end) wins over the caller's `centered` hint, like indsin::paintInto().
        val alignMode = when (attrs.optString("textAlign").ifBlank { attrs.optString("text_align") }.trim().lowercase()) {
            "center" -> 1
            "right", "end" -> 2
            "left", "start" -> 0
            else -> if (centered) 1 else 0
        }
        textPaint.isAntiAlias = true
        val savedTypeface = textPaint.typeface
        textPaint.typeface = fxTypeface(resolveTypeface(attrs), attrs)

        val hPad = 4f
        val available = max(4f, rect.width() - hPad * 2f)

        if (singleLine) {
            val truncated = TextUtils.ellipsize(text, textPaint, available, TextUtils.TruncateAt.END)
            val textWidth = textPaint.measureText(truncated, 0, truncated.length)
            val startX = when (alignMode) { 1 -> rect.left + (rect.width() - textWidth) / 2f; 2 -> rect.right - hPad - textWidth; else -> rect.left + hPad }
            val baseline = rect.top + rect.height() / 2f - (textPaint.descent() + textPaint.ascent()) / 2f
            canvas.drawText(truncated, 0, truncated.length, startX, baseline, textPaint)
            if (fxActive) fxOverline(canvas, attrs, startX, baseline, textWidth)
            textPaint.typeface = savedTypeface
            fxResetTextStyle()
            return
        }

        // Real multi-line body text: wrap, then draw one line per row filling the box top-down —
        // the box's height was sized by indsin::measureText for exactly this many lines * lineHeight,
        // so no vertical centering of the whole block is needed (it already fills the box).
        val lineHeight = textPaint.textSize * (attrs.optString("line_height").toFloatOrNull()?.takeIf { it in 0.5f..4f } ?: 1.4f)
        var maxLines = max(1, (rect.height() / lineHeight).toInt())
        attrs.optString("maxLines").toIntOrNull()?.let { if (it > 0) maxLines = min(maxLines, it) }

        var lines = wrapLines(text, textPaint, available)
        val overflowed = lines.size > maxLines
        if (overflowed) lines = lines.subList(0, maxLines)

        var baseline = rect.top - textPaint.ascent()
        for ((i, rawLine) in lines.withIndex()) {
            val isLastVisible = i == lines.lastIndex
            val line = if (overflowed && isLastVisible)
                TextUtils.ellipsize(rawLine, textPaint, available, TextUtils.TruncateAt.END).toString()
            else rawLine
            val lineWidth = textPaint.measureText(line)
            val startX = when (alignMode) { 1 -> rect.left + (rect.width() - lineWidth) / 2f; 2 -> rect.right - hPad - lineWidth; else -> rect.left + hPad }
            canvas.drawText(line, startX, baseline, textPaint)
            if (fxActive) fxOverline(canvas, attrs, startX, baseline, lineWidth)
            baseline += lineHeight
        }
        textPaint.typeface = savedTypeface
        fxResetTextStyle()
    }

    // ---- Fx (s="…") في المعاينة الحية: ما تكتبه الرموز ولا يرسمه المسار الأصلي من السمات الخام ----------------------
    // font_weight/fw · italic/i · letter_spacing/ls · line_height/lh · text_transform/up low cap · decoration/underline/strike/overline ·
    // text_shadow/ts · text_gradient/tg. الألوان تصل محلولة من المحرك (rattrs) فتعمل أدوار الثيم ودوال اللون كما في الويب.

    private fun fxTransformText(text: String, attrs: JSONObject): String {
        val mode = attrs.optString("fx_transform").ifBlank { attrs.optString("text_transform") }.trim().lowercase()
        return when (mode) {
            "uppercase" -> text.uppercase()
            "lowercase" -> text.lowercase()
            "capitalize" -> text.split(' ').joinToString(" ") { w -> w.replaceFirstChar { c -> c.uppercaseChar() } }
            else -> text
        }
    }

    private fun fxTypeface(base: android.graphics.Typeface, attrs: JSONObject): android.graphics.Typeface {
        val w = (attrs.optString("font_weight").toFloatOrNull() ?: attrs.optString("fx_weight").toFloatOrNull())?.toInt()?.coerceIn(100, 900)
        val italic = attrs.optString("italic").equals("true", true) || attrs.optString("fx_italic").equals("true", true)
        if (w == null && !italic) return base
        val weight = w ?: if (textPaint.isFakeBoldText) 700 else 400
        textPaint.isFakeBoldText = false // الوزن صار في الخط نفسه: لا تغميق مزدوج
        return android.graphics.Typeface.create(base, weight, italic)
    }

    /** يضبط textPaint لخصائص Fx؛ يعيد true إن لزم تنظيف/خط علوي بعد الرسم. */
    private fun fxApplyTextStyle(rect: RectF, attrs: JSONObject, sizeSp: Float): Boolean {
        var active = false
        if (attrs.optString("font_weight").isNotBlank() || attrs.optString("fx_weight").isNotBlank()) textPaint.isFakeBoldText = false
        attrs.optString("letter_spacing").toFloatOrNull()?.let { textPaint.letterSpacing = it / max(1f, sizeSp); active = true }
        val deco = attrs.optString("decoration").trim().lowercase()
        if (deco == "underline" || attrs.optString("underline").equals("true", true)) { textPaint.isUnderlineText = true; active = true }
        if (deco == "line-through") { textPaint.isStrikeThruText = true; active = true }
        if (deco == "overline") active = true
        val ts = attrs.optString("fx_ts").trim().split(' ').filter { it.isNotEmpty() }
        if (ts.size >= 4) {
            val dx = ts[0].toFloatOrNull(); val dy = ts[1].toFloatOrNull(); val blur = ts[2].toFloatOrNull()
            if (dx != null && dy != null && blur != null) { textPaint.setShadowLayer(max(0.01f, blur), dx, dy, parseHexColor(ts[3], Color.argb(90, 0, 0, 0))); active = true }
        }
        val tg = attrs.optString("text_gradient").takeIf { it.contains(',') }
        if (tg != null) {
            val parts = tg.split(',').map { it.trim() }
            val ang = parts.lastOrNull()?.toFloatOrNull()
            val cols = (if (ang != null) parts.dropLast(1) else parts).map { parseHexColor(it, textPaint.color) }.toIntArray()
            if (cols.size >= 2) { textPaint.shader = gradientShader(rect, cols[0], cols[cols.size - 1], ang ?: 90f, cols); active = true }
        }
        return active
    }

    private fun fxOverline(canvas: Canvas, attrs: JSONObject, x: Float, baseline: Float, width: Float) {
        if (attrs.optString("decoration").trim().lowercase() != "overline") return
        val y = baseline + textPaint.ascent()
        val savedStyle = strokePaint.color
        strokePaint.color = textPaint.color; strokePaint.strokeWidth = max(1f, textPaint.textSize / 14f)
        canvas.drawLine(x, y, x + width, y, strokePaint)
        strokePaint.color = savedStyle
    }

    private fun fxResetTextStyle() {
        textPaint.letterSpacing = 0f
        textPaint.isUnderlineText = false
        textPaint.isStrikeThruText = false
        textPaint.clearShadowLayer()
        textPaint.shader = null
    }

    // يدمج ما حلّه المحرك (rattrs: ألوان gradient/shadowColor/… بعد دور الثيم) وكتلة typo (وزن/مائل/تحويل/ظلّ نص) في attrs
    // كي ترسمها دوال الرسم أدناه بلا معرفة بالثيم. آمن للتكرار.
    private fun foldResolved(node: JSONObject) {
        val attrs = node.optJSONObject("attrs")
        if (attrs != null) {
            node.optJSONObject("rattrs")?.let { r -> r.keys().forEach { k -> attrs.put(k, r.optString(k)) } }
            node.optJSONObject("typo")?.let { ty ->
                if (ty.has("weight") && !attrs.has("fx_weight")) attrs.put("fx_weight", ty.optInt("weight").toString())
                if (ty.optBoolean("italic", false)) attrs.put("fx_italic", "true")
                ty.optString("transform").takeIf { it.isNotBlank() && it != "none" }?.let { attrs.put("fx_transform", it) }
                ty.optJSONArray("textShadow")?.optJSONObject(0)?.let { s ->
                    val rgb = s.optString("color", "#000000").removePrefix("#")
                    val a = (s.optDouble("alpha", 1.0).coerceIn(0.0, 1.0) * 255).toInt()
                    if (rgb.length == 6) attrs.put("fx_ts", "${s.optDouble("dx", 0.0)} ${s.optDouble("dy", 0.0)} ${s.optDouble("blur", 0.0)} #$rgb" + String.format(java.util.Locale.US, "%02X", a))
                }
            }
        }
        val kids = node.optJSONArray("children") ?: return
        for (i in 0 until kids.length()) kids.optJSONObject(i)?.let(::foldResolved)
    }

    // ---- chat message formatting (`format=` on a Text node — see the Kind.TEXT dispatch above)
    // ----

    private val defaultCodeBg = Color.rgb(18, 19, 26) // dark, distinct from defaultCard/Bubble fill
    private val defaultCodeText = Color.rgb(180, 230, 180) // faint terminal-green, readable on dark bg

    /** `format="code"`: a monospace block with its own dark rounded background, matching how a
     * real code fence renders in a chat client. Reuses [drawBox]/[drawText] as-is (no new paint
     * fields) — only the typeface and the two default colors differ from plain body text. */
    private fun drawCodeText(canvas: Canvas, rect: RectF, attrs: JSONObject, text: String, fallbackColor: Int) {
        if (text.isEmpty() || rect.width() <= 0f || rect.height() <= 0f) return
        drawBox(canvas, rect, JSONObject().apply {
            // an explicit color= on the Strand still governs the bubble itself (drawBox already
            // reads attrs.color); the code block only supplies its own fallback background.
            if (attrs.has("color")) put("color", attrs.optString("color"))
            if (attrs.has("radius")) put("radius", attrs.optString("radius"))
        }, defaultCodeBg, defaultRadius = 8f)

        val savedTypeface = textPaint.typeface
        textPaint.typeface = android.graphics.Typeface.MONOSPACE
        try {
            drawText(canvas, rect, attrs, text, if (attrs.has("color")) fallbackColor else defaultCodeText)
        } finally {
            textPaint.typeface = savedTypeface // textPaint is a shared field — never leak this elsewhere
        }
    }

    /** One word plus whether it should render bold (i.e. it came from inside a `**...**` span). */
    private data class MdWord(val text: String, val bold: Boolean)

    /** Splits `text` on `**bold**` markers into a flat word list tagged bold/not-bold. Only bold
     * spans are supported (the one inline style `botReplyMarkdown` callers reach for most, e.g.
     * "بإمكانك تفعيل الحساب من **الإعدادات > الحساب > تفعيل**" from
     * examples/chatbot_container_demo.rin) — anything fancier (headings, links, code spans inside
     * markdown) still shows as plain text with its literal `**`/`` ` ``/`#` markers rather than
     * silently dropping content, which is the safer failure mode for a chat transcript. */
    private fun parseMarkdownWords(text: String): List<MdWord> {
        val words = mutableListOf<MdWord>()
        var bold = false
        var i = 0
        val sb = StringBuilder()
        fun flushWord() { if (sb.isNotEmpty()) { words.add(MdWord(sb.toString(), bold)); sb.clear() } }
        while (i < text.length) {
            val c = text[i]
            if (c == '*' && i + 1 < text.length && text[i + 1] == '*') {
                flushWord()
                bold = !bold
                i += 2
                continue
            }
            if (c == ' ') { flushWord(); i++; continue }
            sb.append(c)
            i++
        }
        flushWord()
        return words
    }

    /** `format="markdown"`: wraps like plain body text (same `available`/`lineHeight` box the
     * caller's box was already sized for) but renders `**bold**` spans in real bold, word by
     * word, instead of drawing the literal asterisks. RTL scripts (Arabic, as in this project's
     * own chat examples) still lay out left-to-right word-by-word here, same simplification
     * [wrapLines] already makes for plain text above — a real bidi run reorder is out of scope for
     * this renderer. */
    private fun drawMarkdownText(canvas: Canvas, rect: RectF, attrs: JSONObject, text: String, fallbackColor: Int) {
        if (text.isEmpty() || rect.width() <= 0f || rect.height() <= 0f) return
        val sizeSp = resolveFontSize(attrs, 14f)
        textPaint.color = parseHexColor(attrs.optString("color").ifBlank { null }, fallbackColor)
        textPaint.textSize = sizeSp
        textPaint.isAntiAlias = true

        val hPad = 4f
        val available = max(4f, rect.width() - hPad * 2f)
        val spaceWidth = run { textPaint.isFakeBoldText = false; textPaint.measureText(" ") }

        // Greedy word-wrap identical in spirit to wrapLines(), but keeping each word's bold flag
        // (measuring width for bold words with isFakeBoldText=true, since bold glyphs are wider).
        val words = parseMarkdownWords(text)
        val lines = mutableListOf<MutableList<MdWord>>(mutableListOf())
        var lineWidth = 0f
        for (w in words) {
            textPaint.isFakeBoldText = w.bold
            val wWidth = textPaint.measureText(w.text)
            val current = lines.last()
            val candidateWidth = if (current.isEmpty()) wWidth else lineWidth + spaceWidth + wWidth
            if (current.isNotEmpty() && candidateWidth > available) {
                lines.add(mutableListOf(w))
                lineWidth = wWidth
            } else {
                current.add(w)
                lineWidth = candidateWidth
            }
        }

        val lineHeight = textPaint.textSize * 1.4f
        var maxLines = max(1, (rect.height() / lineHeight).toInt())
        attrs.optString("maxLines").toIntOrNull()?.let { if (it > 0) maxLines = min(maxLines, it) }
        val visibleLines = if (lines.size > maxLines) lines.subList(0, maxLines) else lines

        var baseline = rect.top - textPaint.ascent()
        for (line in visibleLines) {
            var x = rect.left + hPad
            for (w in line) {
                textPaint.isFakeBoldText = w.bold
                canvas.drawText(w.text, x, baseline, textPaint)
                x += textPaint.measureText(w.text) + spaceWidth
            }
            baseline += lineHeight
        }
        textPaint.isFakeBoldText = false // textPaint is shared — never leave bold set for the next node
    }

    private fun drawDivider(canvas: Canvas, rect: RectF, attrs: JSONObject, fallback: Int) {
        fillPaint.shader = null
        fillPaint.clearShadowLayer()
        fillPaint.color = parseHexColor(attrs.optString("color").ifBlank { null }, fallback)
        canvas.drawRect(rect, fillPaint)
    }

    private fun mediaSource(attrs: JSONObject): String =
        attrs.optString("video_url").ifBlank { attrs.optString("src") }

    private fun isRemoteUrl(value: String): Boolean =
        value.startsWith("https://", true) || value.startsWith("http://", true)

    // ---- مشغّل الفيديو من الإنترنت: YouTube · Vimeo · Dailymotion (تضمين WebView) · ملفات مباشرة/HLS (VideoView) ·
    //      أي صفحة تضمين (WebView). خيارات الوسم: autoplay loop muted controls(=true) start(ثوانٍ). يطابق rin_indsin_video.h. ----
    private fun videoProviderOf(value: String): String {
        val u = value.trim()
        val l = u.lowercase()
        if (!l.startsWith("http://") && !l.startsWith("https://")) return "none"
        Regex("(?:youtube(?:-nocookie)?\\.com/(?:watch\\?(?:.*&)?v=|embed/|shorts/|live/|v/)|youtu\\.be/)([A-Za-z0-9_-]{6,15})", RegexOption.IGNORE_CASE).find(u)?.let { return "youtube" }
        if (Regex("vimeo\\.com/(?:video/|channels/[^/]+/|groups/[^/]+/videos/)?[0-9]{5,12}", RegexOption.IGNORE_CASE).containsMatchIn(u)) return "vimeo"
        if (Regex("(?:dailymotion\\.com/(?:embed/)?video/|dai\\.ly/)[A-Za-z0-9]+", RegexOption.IGNORE_CASE).containsMatchIn(u)) return "dailymotion"
        val path = l.substringBefore('?').substringBefore('#')
        if (listOf(".mp4", ".m4v", ".mov", ".webm", ".mkv", ".3gp", ".avi", ".ogv", ".m3u8", ".mpd", ".ts").any { path.endsWith(it) }) return "direct"
        return "page"
    }

    private fun videoStartSeconds(url: String, attrs: JSONObject): Int {
        attrs.optString("start").toDoubleOrNull()?.let { if (it > 0) return it.toInt() }
        val raw = Regex("[?&#](?:t|start)=([0-9hms]+)").find(url)?.groupValues?.get(1) ?: return 0
        if (raw.all { it.isDigit() }) return raw.toInt()
        var total = 0; var cur = 0
        for (c in raw) when {
            c.isDigit() -> cur = cur * 10 + (c - '0')
            c == 'h' -> { total += cur * 3600; cur = 0 }
            c == 'm' -> { total += cur * 60; cur = 0 }
            c == 's' -> { total += cur; cur = 0 }
        }
        return total
    }

    private fun mediaFlag(attrs: JSONObject, key: String, default: Boolean): Boolean {
        val v = attrs.optString(key).lowercase()
        return if (v.isEmpty()) default else !(v == "false" || v == "0" || v == "no")
    }

    private fun videoEmbedUrl(url: String, attrs: JSONObject): String {
        val autoplay = mediaFlag(attrs, "autoplay", false); val loop = mediaFlag(attrs, "loop", false)
        val muted = mediaFlag(attrs, "muted", false) || (autoplay && !mediaFlag(attrs, "_gesture", false)); val controls = mediaFlag(attrs, "controls", true)
        val start = videoStartSeconds(url, attrs)
        fun b(v: Boolean) = if (v) "1" else "0"
        return when (videoProviderOf(url)) {
            "youtube" -> {
                val id = Regex("(?:v=|youtu\\.be/|shorts/|embed/|live/|v/)([A-Za-z0-9_-]{6,15})").find(url)?.groupValues?.get(1) ?: return url
                "https://www.youtube-nocookie.com/embed/$id?rel=0&playsinline=1&controls=${b(controls)}" +
                    (if (autoplay) "&autoplay=1" else "") + (if (muted) "&mute=1" else "") +
                    (if (loop) "&loop=1&playlist=$id" else "") + (if (start > 0) "&start=$start" else "")
            }
            "vimeo" -> {
                val id = Regex("([0-9]{5,12})").find(url.substringAfter("vimeo.com"))?.groupValues?.get(1) ?: return url
                "https://player.vimeo.com/video/$id?playsinline=1&controls=${b(controls)}" +
                    (if (autoplay) "&autoplay=1" else "") + (if (muted) "&muted=1" else "") + (if (loop) "&loop=1" else "") +
                    (if (start > 0) "#t=${start}s" else "")
            }
            "dailymotion" -> {
                val id = Regex("(?:video/|dai\\.ly/)([A-Za-z0-9]+)").find(url)?.groupValues?.get(1) ?: return url
                "https://www.dailymotion.com/embed/video/$id?controls=$controls" +
                    (if (autoplay) "&autoplay=1" else "") + (if (muted) "&mute=1" else "") + (if (start > 0) "&start=$start" else "")
            }
            else -> url
        }
    }

    private fun videoAutoThumb(url: String): String = when (videoProviderOf(url)) {
        "youtube" -> Regex("(?:v=|youtu\\.be/|shorts/|embed/|live/|v/)([A-Za-z0-9_-]{6,15})").find(url)?.groupValues?.get(1)?.let { "https://img.youtube.com/vi/$it/hqdefault.jpg" } ?: ""
        "dailymotion" -> Regex("(?:video/|dai\\.ly/)([A-Za-z0-9]+)").find(url)?.groupValues?.get(1)?.let { "https://www.dailymotion.com/thumbnail/video/$it" } ?: ""
        else -> ""
    }

    private fun mediaOptionsKey(attrs: JSONObject) =
        listOf("autoplay", "loop", "muted", "controls", "start", "facade", "poster", "thumbnail", "animated", "preview", "title").joinToString(",") { attrs.optString(it) }

    // ---- مصغّرات الفيديو: صورة ثابتة (poster=/thumbnail= أو تلقائية)، ومصغّرة متحركة (animated=true أو preview=…) ----
    private val thumbCache = object : android.util.LruCache<String, android.graphics.Bitmap>(24) {}
    private val thumbExecutor = java.util.concurrent.Executors.newFixedThreadPool(2)

    private fun fetchBitmap(url: String, maxW: Int = 640): android.graphics.Bitmap? {
        thumbCache.get(url)?.let { return it }
        return try {
            val c = java.net.URL(url).openConnection() as java.net.HttpURLConnection
            c.connectTimeout = 8000; c.readTimeout = 8000
            val bytes = c.inputStream.use { it.readBytes() }
            val o = android.graphics.BitmapFactory.Options().apply { inJustDecodeBounds = true }
            android.graphics.BitmapFactory.decodeByteArray(bytes, 0, bytes.size, o)
            var sample = 1; while (o.outWidth / (sample * 2) >= maxW) sample *= 2
            val bmp = android.graphics.BitmapFactory.decodeByteArray(bytes, 0, bytes.size,
                android.graphics.BitmapFactory.Options().apply { inSampleSize = sample })
            bmp?.also { thumbCache.put(url, it) }
        } catch (_: Throwable) { null }
    }

    /** لقطات من الفيديو نفسه (ملف مباشر): 4 مواضع موزّعة على مدّته. */
    private fun retrieveFrames(url: String): List<android.graphics.Bitmap> {
        val out = mutableListOf<android.graphics.Bitmap>()
        val r = android.media.MediaMetadataRetriever()
        try {
            r.setDataSource(url, HashMap())
            val durMs = r.extractMetadata(android.media.MediaMetadataRetriever.METADATA_KEY_DURATION)?.toLongOrNull() ?: 0L
            for (f in listOf(0.05, 0.3, 0.55, 0.8)) {
                val bmp = r.getFrameAtTime((durMs * f * 1000).toLong(), android.media.MediaMetadataRetriever.OPTION_CLOSEST_SYNC) ?: continue
                val w = 480; val h = (bmp.height * (w.toFloat() / bmp.width)).toInt().coerceAtLeast(1)
                out += android.graphics.Bitmap.createScaledBitmap(bmp, w, h, true)
            }
        } catch (_: Throwable) {} finally { try { r.release() } catch (_: Throwable) {} }
        return out
    }

    /** حاوية مشغّل واحدة: واجهة المصغّرة (facade) ثم الوسيط (VideoView/WebView) + مؤشّر تحميل + رسالة خطأ بإعادة محاولة. */
    private inner class RemoteMediaBox(ctx: Context, val url: String, val attrs: JSONObject) : FrameLayout(ctx) {
        private var media: View? = null
        private var released = false
        private val provider = videoProviderOf(url)
        private val ui = android.os.Handler(android.os.Looper.getMainLooper())
        private val spinner = android.widget.ProgressBar(ctx).apply { isIndeterminate = true; visibility = View.GONE }
        private val errorView = android.widget.TextView(ctx).apply {
            setTextColor(Color.WHITE); textSize = 13f; gravity = android.view.Gravity.CENTER
            visibility = View.GONE
        }
        private var facade: FrameLayout? = null
        private var facadeImage: android.widget.ImageView? = null
        private var previewVideo: VideoView? = null
        private var frames: List<android.graphics.Bitmap> = emptyList()
        private var frameIdx = 0
        private val cycler = object : Runnable {
            override fun run() {
                if (released || facade == null || frames.size < 2) return
                frameIdx = (frameIdx + 1) % frames.size
                facadeImage?.let { iv ->
                    iv.animate().alpha(0.55f).setDuration(120).withEndAction {
                        iv.setImageBitmap(frames[frameIdx]); iv.animate().alpha(1f).setDuration(180).start()
                    }.start()
                }
                ui.postDelayed(this, 1000)
            }
        }
        private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()

        init {
            setBackgroundColor(Color.BLACK)
            addView(spinner, LayoutParams(dp(36), dp(36), android.view.Gravity.CENTER))
            addView(errorView, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT, android.view.Gravity.CENTER))
            errorView.setOnClickListener { play() }
            if (mediaFlag(attrs, "facade", true) && !mediaFlag(attrs, "autoplay", false)) showFacade() else play()
        }

        private fun fail(msg: String) {
            spinner.visibility = View.GONE
            errorView.text = "$msg\n(tap to retry)"
            errorView.visibility = View.VISIBLE
        }

        // ---------- المصغّرة ----------
        private fun showFacade() {
            val f = FrameLayout(context).apply { setBackgroundColor(Color.BLACK) }
            val img = android.widget.ImageView(context).apply { scaleType = android.widget.ImageView.ScaleType.CENTER_CROP }
            f.addView(img, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
            val dim = View(context).apply { setBackgroundColor(Color.argb(60, 0, 0, 0)) }
            f.addView(dim, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
            val play = android.widget.TextView(context).apply {
                text = "▶"; setTextColor(Color.rgb(30, 31, 40)); textSize = 22f; gravity = android.view.Gravity.CENTER
                background = android.graphics.drawable.GradientDrawable().apply { shape = android.graphics.drawable.GradientDrawable.OVAL; setColor(Color.argb(220, 255, 255, 255)) }
            }
            f.addView(play, LayoutParams(dp(56), dp(56), android.view.Gravity.CENTER))
            val label = when (provider) { "youtube" -> "YouTube"; "vimeo" -> "Vimeo"; "dailymotion" -> "Dailymotion"; "direct" -> if (url.substringBefore('?').endsWith(".m3u8")) "HLS" else "Video"; else -> "" }
            if (label.isNotEmpty()) f.addView(android.widget.TextView(context).apply {
                text = label; setTextColor(Color.WHITE); textSize = 11f; setPadding(dp(8), dp(2), dp(8), dp(2))
                background = android.graphics.drawable.GradientDrawable().apply { cornerRadius = dp(10).toFloat(); setColor(Color.argb(150, 0, 0, 0)) }
            }, LayoutParams(LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT, android.view.Gravity.TOP or android.view.Gravity.START).apply { setMargins(dp(8), dp(8), 0, 0) })
            val title = attrs.optString("title")
            if (title.isNotEmpty()) f.addView(android.widget.TextView(context).apply {
                text = title; setTextColor(Color.WHITE); textSize = 13f; maxLines = 1; ellipsize = TextUtils.TruncateAt.END
                setBackgroundColor(Color.argb(140, 0, 0, 0)); setPadding(dp(10), dp(5), dp(10), dp(5))
            }, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.WRAP_CONTENT, android.view.Gravity.BOTTOM))
            f.setOnClickListener { play() }
            facade = f; facadeImage = img
            addView(f, 0, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
            loadThumbnails(img)
        }

        private fun loadThumbnails(img: android.widget.ImageView) {
            val poster = attrs.optString("poster").ifBlank { attrs.optString("thumbnail") }.ifBlank { videoAutoThumb(url) }
            val preview = attrs.optString("preview").trim()
            val animated = mediaFlag(attrs, "animated", false) || preview.isNotEmpty()
            val pl = preview.lowercase().substringBefore('?')
            // 1) معاينة بصورة متحركة (gif/webp) أو مقطع قصير صامت
            if (preview.isNotEmpty() && (pl.endsWith(".gif") || pl.endsWith(".webp")) && android.os.Build.VERSION.SDK_INT >= 28) {
                thumbExecutor.execute {
                    try {
                        val c = java.net.URL(preview).openConnection() as java.net.HttpURLConnection
                        val bytes = c.inputStream.use { it.readBytes() }
                        val d = android.graphics.ImageDecoder.decodeDrawable(android.graphics.ImageDecoder.createSource(java.nio.ByteBuffer.wrap(bytes)))
                        ui.post { if (!released && facade != null) { img.setImageDrawable(d); (d as? android.graphics.drawable.AnimatedImageDrawable)?.also { it.repeatCount = android.graphics.drawable.AnimatedImageDrawable.REPEAT_INFINITE; it.start() } } }
                    } catch (_: Throwable) { ui.post { staticOrFrames(img, poster, false) } }
                }
                return
            }
            if (preview.isNotEmpty() && (pl.endsWith(".mp4") || pl.endsWith(".webm") || pl.endsWith(".m3u8"))) {
                staticOrFrames(img, poster, false)   // الصورة الثابتة تظهر حتى يجهز المقطع
                previewVideo = VideoView(context).apply {
                    setVideoURI(Uri.parse(preview))
                    setOnPreparedListener { mp -> mp.isLooping = true; mp.setVolume(0f, 0f); start(); img.visibility = View.INVISIBLE }
                    setOnErrorListener { _, _, _ -> img.visibility = View.VISIBLE; true }
                }
                facade?.addView(previewVideo, 1, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT, android.view.Gravity.CENTER))
                return
            }
            staticOrFrames(img, poster, animated)
        }

        /** صورة ثابتة؛ ومع animated تتناوب لقطات (يوتيوب 1/2/3.jpg أو لقطات من الملف المباشر). */
        private fun staticOrFrames(img: android.widget.ImageView, poster: String, animated: Boolean) {
            thumbExecutor.execute {
                val list = mutableListOf<android.graphics.Bitmap>()
                if (animated) {
                    when (provider) {
                        "youtube" -> {
                            val id = Regex("(?:v=|youtu\\.be/|shorts/|embed/|live/|v/)([A-Za-z0-9_-]{6,15})").find(url)?.groupValues?.get(1)
                            if (id != null) for (i in 1..3) fetchBitmap("https://img.youtube.com/vi/$id/$i.jpg")?.let { list += it }
                        }
                        "direct" -> list += retrieveFrames(url)
                    }
                }
                val first = if (poster.isNotBlank()) fetchBitmap(poster) else null
                if (first != null) list.add(0, first)
                ui.post {
                    if (released || facade == null || list.isEmpty()) return@post
                    frames = list; frameIdx = 0
                    img.setImageBitmap(list[0])
                    if (list.size > 1) ui.postDelayed(cycler, 1000)
                }
            }
        }

        // ---------- التشغيل ----------
        /** يبدأ المشغّل الحقيقي (بعد لمس المصغّرة يُعدّ تفاعلاً يسمح بالتشغيل بصوت). */
        fun play() {
            val fromFacade = facade != null
            dropFacade()
            val a = if (fromFacade) JSONObject(attrs.toString()).put("autoplay", "true").put("_gesture", "true") else attrs
            load(a)
        }

        private fun dropFacade() {
            ui.removeCallbacks(cycler)
            previewVideo?.stopPlayback(); previewVideo = null
            facade?.let { removeView(it) }
            facade = null; facadeImage = null
        }

        private fun load(a: JSONObject) {
            releaseMediaOnly()
            errorView.visibility = View.GONE; spinner.visibility = View.VISIBLE
            val autoplay = mediaFlag(a, "autoplay", false)
            val mediaUrl: String = url
            val view: View = if (provider == "direct") {
                VideoView(context).apply {
                    if (mediaFlag(a, "controls", true)) {
                        val controller = MediaController(context); controller.setAnchorView(this); setMediaController(controller)
                    }
                    setVideoURI(Uri.parse(url))
                    setOnPreparedListener { mp ->
                        spinner.visibility = View.GONE
                        mp.isLooping = mediaFlag(a, "loop", false)
                        if (mediaFlag(a, "muted", false)) mp.setVolume(0f, 0f)
                        val st = videoStartSeconds(url, a); if (st > 0) seekTo(st * 1000)
                        if (autoplay) start()
                    }
                    setOnErrorListener { _, _, _ -> fail("Video unavailable"); true }
                }
            } else {
                WebView(context).apply {
                    settings.javaScriptEnabled = true
                    settings.domStorageEnabled = true
                    settings.mediaPlaybackRequiresUserGesture = !autoplay
                    settings.loadWithOverviewMode = true
                    webChromeClient = android.webkit.WebChromeClient()
                    webViewClient = object : WebViewClient() {
                        override fun onPageFinished(view: WebView?, u: String?) { spinner.visibility = View.GONE }
                        override fun onReceivedError(view: WebView?, request: android.webkit.WebResourceRequest?, error: android.webkit.WebResourceError?) {
                            if (request?.isForMainFrame == true) fail("Video unavailable")
                        }
                    }
                    setBackgroundColor(Color.BLACK)
                    loadUrl(videoEmbedUrl(mediaUrl, a))
                }
            }
            media = view
            addView(view, 0, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
        }

        private fun releaseMediaOnly() {
            media?.let { m ->
                if (m is VideoView) m.stopPlayback()
                if (m is WebView) { m.stopLoading(); m.destroy() }
                removeView(m)
            }
            media = null
        }

        fun release() {
            released = true
            ui.removeCallbacksAndMessages(null)
            dropFacade()
            releaseMediaOnly()
        }
    }

    private fun releaseMedia(v: View) {
        when (v) {
            is RemoteMediaBox -> v.release()
            is VideoView -> v.stopPlayback()
            is WebView -> v.destroy()
        }
    }

    /**
     * Real playback for `video_url=`. See the provider note above; the source language stays
     * provider-neutral: authors only write `video_url="..."` (or `<VideoPlayer src=...>`).
     */
    private fun syncRemoteMediaOverlays(root: JSONObject?) {
        if (root == null) return
        val found = mutableListOf<Triple<String, JSONObject, String>>()
        collectVideoUrlNodes(root, found)
        val signature = found.joinToString("|") { "${it.first}:${it.third}:${mediaOptionsKey(it.second.optJSONObject("attrs") ?: JSONObject())}" }
        if (signature == lastRemoteMediaSignature) {
            mainHandler.post { updateRemoteMediaLayout(found) }
            return
        }
        lastRemoteMediaSignature = signature
        remoteMediaViews.values.forEach { v -> removeView(v); releaseMedia(v) }
        remoteMediaViews.clear()

        found.forEach { (name, node, url) ->
            if (!isRemoteUrl(url)) return@forEach
            val view = RemoteMediaBox(context, url, node.optJSONObject("attrs") ?: JSONObject())
            remoteMediaViews[name] = view
            addView(view, FrameLayout.LayoutParams(1, 1))
        }
        mainHandler.post { updateRemoteMediaLayout(found) }
    }

    private fun collectVideoUrlNodes(node: JSONObject, out: MutableList<Triple<String, JSONObject, String>>) {
        val kind = node.optString("kind")
        val attrs = node.optJSONObject("attrs") ?: JSONObject()
        if (kind == Kind.VIDEO) {
            val url = attrs.optString("video_url").trim()
            if (url.isNotBlank()) out += Triple(node.optString("name"), node, url)
        }
        val children = node.optJSONArray("children") ?: return
        for (i in 0 until children.length()) children.optJSONObject(i)?.let { collectVideoUrlNodes(it, out) }
    }

    private fun updateRemoteMediaLayout(found: List<Triple<String, JSONObject, String>>) {
        val scale = previewScale().coerceAtLeast(0.0001f)
        found.forEach { (name, node, _) ->
            val v = remoteMediaViews[name] ?: return@forEach
            val x = (node.optDouble("x", 0.0) * scale).toInt()
            val y = (node.optDouble("y", 0.0) * scale).toInt()
            val w = max(1, (node.optDouble("w", 1.0) * scale).toInt())
            val h = max(1, (node.optDouble("h", 1.0) * scale).toInt())
            val lp = (v.layoutParams as? FrameLayout.LayoutParams) ?: FrameLayout.LayoutParams(w, h)
            lp.width = w; lp.height = h; lp.leftMargin = x; lp.topMargin = y
            v.layoutParams = lp
            v.visibility = View.VISIBLE
        }
        remoteMediaViews.keys.filter { n -> found.none { it.first == n } }.forEach { n ->
            remoteMediaViews.remove(n)?.let { removeView(it); releaseMedia(it) }
        }
    }

    /**
     * Creates WebViews only for explicit HTML-capability nodes. Supported forms are:
     *   @element.WebView=name html="<button>...</button>";
     *   @element.WebView=name url="https://...";
     *   @element.WebView=name src="https://...";
     *
     * The native Indsin Fabric still owns the node geometry. This method merely mounts the HTML
     * renderer at that geometry, so HTML can assist the preview without becoming another preview
     * engine. No Rin code is evaluated by WebView.
     */
    private fun syncHtmlAssistOverlays(root: JSONObject?) {
        if (root == null) return
        val found = mutableListOf<Triple<String, JSONObject, String>>()
        collectHtmlAssistNodes(root, found)
        val signature = found.joinToString("|") { "${it.first}:${it.third}" }
        if (signature == lastHtmlAssistSignature) {
            mainHandler.post { updateHtmlAssistLayout(found) }
            return
        }
        lastHtmlAssistSignature = signature

        // Previously these WebViews were destroyed but never removed from this FrameLayout, so stale
        // ghost views kept covering the preview after the page/signature changed.
        htmlAssistViews.values.forEach { removeView(it); it.stopLoading(); it.destroy() }
        htmlAssistViews.clear()

        found.forEach { (name, attrsNode, payload) ->
            val web = WebView(context).apply {
                settings.javaScriptEnabled = true
                settings.domStorageEnabled = true
                settings.allowFileAccess = true
                settings.allowContentAccess = true
                settings.mediaPlaybackRequiresUserGesture = true
                setBackgroundColor(Color.TRANSPARENT)
                webViewClient = WebViewClient()
                // A tiny, deliberately non-Rin bridge. HTML may request a normal Indsin tap by
                // coordinates, but all Rin execution remains in IndsinPreviewManager/native C++.
                val bridgeNode = attrsNode
                addJavascriptInterface(object {
                    @android.webkit.JavascriptInterface
                    fun invalidatePreview() { mainHandler.post { invalidate() } }

                    /** HTML -> the same native Indsin/Rin event path; never executes Rin in JS. */
                    @android.webkit.JavascriptInterface
                    fun tap() {
                        val rx = bridgeNode.optDouble("x", 0.0) + bridgeNode.optDouble("w", 0.0) / 2.0
                        val ry = bridgeNode.optDouble("y", 0.0) + bridgeNode.optDouble("h", 0.0) / 2.0
                        mainHandler.post { IndsinPreviewManager.tap(rx, ry) }
                    }
                }, "RinPreview")
                if (payload.startsWith("http://") || payload.startsWith("https://")) {
                    loadUrl(payload)
                } else {
                    val baseHtml = """
                        <!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1,user-scalable=no'>
                        <style>html,body{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:transparent}</style>
                        </head><body>$payload<script>
                        document.addEventListener('click',function(){ if(window.RinPreview){ window.RinPreview.tap(); } },true);
                        </script></body></html>
                    """.trimIndent()
                    loadDataWithBaseURL("https://rin.local/", baseHtml, "text/html", "UTF-8", null)
                }
            }
            htmlAssistViews[name] = web
            addView(web, FrameLayout.LayoutParams(1, 1))
        }
        mainHandler.post { updateHtmlAssistLayout(found) }
    }

    private fun collectHtmlAssistNodes(node: JSONObject, out: MutableList<Triple<String, JSONObject, String>>) {
        val kind = node.optString("kind")
        val attrs = node.optJSONObject("attrs") ?: JSONObject()
        if (kind == Kind.WEBVIEW) {
            val payload = attrs.optString("html").trim()
                .ifBlank { attrs.optString("url").trim() }
                .ifBlank { attrs.optString("src").trim() }
            if (payload.isNotBlank()) out += Triple(node.optString("name"), node, payload)
        }
        val children = node.optJSONArray("children") ?: return
        for (i in 0 until children.length()) children.optJSONObject(i)?.let { collectHtmlAssistNodes(it, out) }
    }

    private fun updateHtmlAssistLayout(found: List<Triple<String, JSONObject, String>>) {
        val scale = previewScale().coerceAtLeast(0.0001f)
        found.forEach { (name, node, _) ->
            val v = htmlAssistViews[name] ?: return@forEach
            val x = (node.optDouble("x", 0.0) * scale).roundToInt()
            val y = (node.optDouble("y", 0.0) * scale).roundToInt()
            val w = max(1, (node.optDouble("w", 1.0) * scale).roundToInt())
            val h = max(1, (node.optDouble("h", 1.0) * scale).roundToInt())
            val lp = (v.layoutParams as? FrameLayout.LayoutParams) ?: FrameLayout.LayoutParams(w, h)
            lp.width = w; lp.height = h; lp.leftMargin = x; lp.topMargin = y
            v.layoutParams = lp
            v.visibility = View.VISIBLE
        }
        htmlAssistViews.keys.filter { n -> found.none { it.first == n } }.forEach { n ->
            htmlAssistViews.remove(n)?.let { removeView(it); it.stopLoading(); it.destroy() }
        }
    }

    /** Resolves `src=` to a real file: relative paths are relative to the current project's root
     * (same root save/installation/file already use — [RinEngine.currentBaseDir]); absolute paths
     * and `file://` URIs are used as-is. Null if nothing exists there. `http(s)://` URLs are not
     * resolved here — see [loadBitmapForRect], which downloads them into [remoteImageCacheFile]
     * first (mirrors resolveTypeface's `font_url=` -> requestRemoteFont handling above). */
    private fun resolveImageFile(src: String): java.io.File? {
        if (src.isBlank() || src.contains("://") && !src.startsWith("file://")) return null // http(s) etc. not fetched here
        val stripped = src.removePrefix("file://")
        val direct = java.io.File(stripped)
        if (direct.isAbsolute) return if (direct.isFile) direct else null
        val base = RinEngine.currentBaseDir()
        if (base.isBlank()) return null
        val relative = java.io.File(base, stripped)
        return if (relative.isFile) relative else null
    }

    /** Disk-cache location for a downloaded remote image, keyed by URL hash — same cache dir
     * naming convention as requestRemoteFont's `rin_fonts/` above, just for images/icons
     * (fetchImage/fetchIcon's real-world counterpart: `<Image src="https://...">` preview). */
    private fun remoteImageCacheFile(url: String): java.io.File {
        val dir = java.io.File(context.cacheDir, "rin_images").apply { mkdirs() }
        return java.io.File(dir, "img_${url.hashCode().toUInt().toString(16)}.bin")
    }

    /** Downloads [url] once into [remoteImageCacheFile], then invalidates so the next
     * [loadBitmapForRect] call decodes it from disk — exact same shape as requestRemoteFont
     * above (Thread + connectTimeout/readTimeout + mainHandler.post{invalidate()}), just for
     * image bytes instead of a font file. Real network I/O never happens on the UI thread. */
    private fun requestRemoteImage(url: String) {
        if (!pendingImageUrls.add(url)) return
        Thread {
            try {
                val target = remoteImageCacheFile(url)
                if (!target.isFile) {
                    val connection = java.net.URL(url).openConnection().apply {
                        connectTimeout = 10000
                        readTimeout = 15000
                        useCaches = true
                    }
                    connection.getInputStream().use { input ->
                        java.io.FileOutputStream(target).use { output -> input.copyTo(output) }
                    }
                }
                mainHandler.post { invalidate() }
            } catch (_: Throwable) {
                // Leave the placeholder showing; a bad/unreachable URL shouldn't crash the preview.
            } finally {
                pendingImageUrls.remove(url)
            }
        }.start()
    }

    /** Decodes (and caches, downsampled to roughly [targetW]x[targetH] to keep memory sane) the
     * bitmap for [src], or null if it can't be resolved/decoded — cached too, so a bad src isn't
     * re-stat'd on every single frame while the preview is live. `http(s)://` sources are
     * downloaded once into disk cache (see [requestRemoteImage]) and decoded from there; until
     * that download lands this returns null so the placeholder shows, same as any unresolved src. */
    private fun loadBitmapForRect(src: String, targetW: Int, targetH: Int): android.graphics.Bitmap? {
        if (src.isBlank() || targetW <= 0 || targetH <= 0) return null
        // data: URIs can be megabytes; String.hashCode() is cached per instance, so key on that
        // instead of building (and hashing) a multi-MB composite string on every frame.
        val cacheKey = if (src.length > 256) "L${src.length}:${src.hashCode()}|$targetW|$targetH" else "$src|$targetW|$targetH"
        bitmapCache.get(cacheKey)?.let { return it }
        if (cacheKey in missingSrc) return null

        // Image Sources: data:image/…;base64,… (also what base64= is normalized to by the engine) decodes in memory.
        if (src.startsWith("data:", ignoreCase = true)) {
            return try {
                val comma = src.indexOf(',')
                if (comma < 0 || !src.substring(0, comma).contains(";base64", ignoreCase = true)) { missingSrc.add(cacheKey); return null }
                val bytes = android.util.Base64.decode(src.substring(comma + 1), android.util.Base64.DEFAULT)
                val bounds = android.graphics.BitmapFactory.Options().apply { inJustDecodeBounds = true }
                android.graphics.BitmapFactory.decodeByteArray(bytes, 0, bytes.size, bounds)
                var sample = 1
                while (bounds.outWidth / (sample * 2) >= targetW && bounds.outHeight / (sample * 2) >= targetH) sample *= 2
                val bmp = android.graphics.BitmapFactory.decodeByteArray(bytes, 0, bytes.size,
                    android.graphics.BitmapFactory.Options().apply { inSampleSize = sample })
                if (bmp != null) bitmapCache.put(cacheKey, bmp) else missingSrc.add(cacheKey)
                bmp
            } catch (t: Throwable) { missingSrc.add(cacheKey); null }
        }

        val file: java.io.File?
        if (isRemoteUrl(src)) {
            val cached = remoteImageCacheFile(src)
            if (cached.isFile) {
                file = cached
            } else {
                requestRemoteImage(src)
                return null // still downloading (or first request just kicked off) — show placeholder for now
            }
        } else {
            file = resolveImageFile(src)
        }
        if (file == null) { missingSrc.add(cacheKey); return null }
        return try {
            val bounds = android.graphics.BitmapFactory.Options().apply { inJustDecodeBounds = true }
            android.graphics.BitmapFactory.decodeFile(file.absolutePath, bounds)
            var sample = 1
            while (bounds.outWidth / (sample * 2) >= targetW && bounds.outHeight / (sample * 2) >= targetH) sample *= 2
            val opts = android.graphics.BitmapFactory.Options().apply { inSampleSize = sample }
            val bmp = android.graphics.BitmapFactory.decodeFile(file.absolutePath, opts)
            if (bmp != null) bitmapCache.put(cacheKey, bmp) else missingSrc.add(cacheKey)
            bmp
        } catch (t: Throwable) {
            missingSrc.add(cacheKey)
            null
        }
    }

    /** Decodes (and caches) a representative frame near the start of the video at [src] as a real
     * thumbnail — same "decode once, cache, remember failures" shape as [loadBitmapForRect] just
     * above, only using MediaMetadataRetriever instead of BitmapFactory since the source is a
     * video container, not a still image. Downsampled to roughly [targetW]x[targetH] for memory. */
    private fun loadVideoThumbnail(src: String, targetW: Int, targetH: Int): android.graphics.Bitmap? {
        if (src.isBlank() || targetW <= 0 || targetH <= 0) return null
        val cacheKey = "$src|$targetW|$targetH"
        videoThumbCache.get(cacheKey)?.let { return it }
        if (cacheKey in missingVideoSrc) return null

        val file = resolveImageFile(src)
        if (file == null) { missingVideoSrc.add(cacheKey); return null }
        val retriever = android.media.MediaMetadataRetriever()
        return try {
            retriever.setDataSource(file.absolutePath)
            val frame = retriever.getFrameAtTime(0L, android.media.MediaMetadataRetriever.OPTION_CLOSEST_SYNC)
            if (frame == null) {
                missingVideoSrc.add(cacheKey)
                null
            } else {
                val scale = min(1f, max(targetW.toFloat() / frame.width, targetH.toFloat() / frame.height))
                val bmp = if (scale < 1f) {
                    android.graphics.Bitmap.createScaledBitmap(
                        frame, max(1, (frame.width * scale).toInt()), max(1, (frame.height * scale).toInt()), true
                    ).also { if (it !== frame) frame.recycle() }
                } else frame
                videoThumbCache.put(cacheKey, bmp)
                bmp
            }
        } catch (t: Throwable) {
            missingVideoSrc.add(cacheKey)
            null
        } finally {
            try { retriever.release() } catch (t: Throwable) { /* best-effort cleanup */ }
        }
    }

    /** Real `<Video src="...">`: draws an actual decoded frame from the file — the same
     * cover-crop + rounded-corner treatment [drawImage] gives a still image — with a dark scrim
     * and a centered play glyph on top so it still reads as "video", not a photo. Falls back to
     * [drawMediaPlaceholder]'s plain glyph+label box when src is blank/unresolvable/undecodable,
     * same relationship [drawImage] already has to [drawImagePlaceholder]. */
    private fun drawVideoPreview(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val src = mediaSource(attrs)
        val thumb = if (src.isNotBlank()) loadVideoThumbnail(src, rect.width().toInt(), rect.height().toInt()) else null
        if (thumb == null) {
            // poster= (أو مصغّرة يوتيوب/Dailymotion تلقائياً) تُرسم كصورة تحت زر التشغيل؛ تغطيها واجهة المشغّل الحقيقية عند التحميل.
            val poster = attrs.optString("poster").ifBlank { videoAutoThumb(src) }
            if (poster.isNotBlank()) {
                try { drawImage(canvas, rect, JSONObject(attrs.toString()).put("src", poster)) } catch (_: Throwable) {}
                fillPaint.shader = null; fillPaint.color = Color.argb(70, 0, 0, 0); canvas.drawRect(rect, fillPaint)
                val kr = min(rect.width(), rect.height()) * 0.16f
                fillPaint.color = Color.argb(210, 255, 255, 255); canvas.drawCircle(rect.centerX(), rect.centerY(), kr, fillPaint)
                fillPaint.color = Color.rgb(30, 31, 40)
                val tri = android.graphics.Path().apply {
                    moveTo(rect.centerX() - kr * 0.3f, rect.centerY() - kr * 0.5f); lineTo(rect.centerX() - kr * 0.3f, rect.centerY() + kr * 0.5f)
                    lineTo(rect.centerX() + kr * 0.5f, rect.centerY()); close() }
                canvas.drawPath(tri, fillPaint)
            } else drawMediaPlaceholder(canvas, rect, attrs, "▶", src)
            return
        }

        val radius = attrs.optString("radius").toFloatOrNull() ?: 8f
        canvas.save()
        val clip = android.graphics.Path().apply { addRoundRect(rect, radius, radius, android.graphics.Path.Direction.CW) }
        canvas.clipPath(clip)
        val bw = thumb.width.toFloat()
        val bh = thumb.height.toFloat()
        val scale = max(rect.width() / bw, rect.height() / bh)
        val dw = bw * scale
        val dh = bh * scale
        val dstLeft = rect.left + (rect.width() - dw) / 2f
        val dstTop = rect.top + (rect.height() - dh) / 2f
        canvas.drawBitmap(thumb, null, RectF(dstLeft, dstTop, dstLeft + dw, dstTop + dh), bitmapPaint)

        // dark scrim so the play glyph reads clearly over any frame content, bright or dark
        fillPaint.shader = null; fillPaint.clearShadowLayer()
        fillPaint.color = Color.argb(70, 0, 0, 0)
        canvas.drawRect(rect, fillPaint)
        canvas.restore()

        // centered play button: translucent white circle + glyph
        val knobRadius = min(rect.width(), rect.height()) * 0.16f
        if (knobRadius > 2f) {
            fillPaint.color = Color.argb(210, 255, 255, 255)
            canvas.drawCircle(rect.centerX(), rect.centerY(), knobRadius, fillPaint)
            textPaint.color = Color.rgb(30, 31, 40)
            textPaint.textSize = knobRadius * 1.1f
            textPaint.isFakeBoldText = false
            val glyph = "▶"
            val gw = textPaint.measureText(glyph)
            canvas.drawText(glyph, rect.centerX() - gw / 2f + knobRadius * 0.08f,
                rect.centerY() - (textPaint.descent() + textPaint.ascent()) / 2f, textPaint)
        }

        if (src.isNotBlank()) {
            drawText(canvas, RectF(rect.left + 6f, rect.bottom - 18f, rect.right - 6f, rect.bottom - 2f),
                attrs, src, Color.argb(220, 255, 255, 255), singleLine = true)
        }
    }

    /** Real `<Image src="...">`: draws the actual decoded bitmap, cropped/rounded to the box the
     * native layout already computed. `fit="contain"` letterboxes instead of the default
     * cover-and-crop. Falls back to [drawImagePlaceholder] when src is blank/unresolvable. */
    private fun drawImage(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        val src = attrs.optString("src")
        val bmp = loadBitmapForRect(src, rect.width().toInt(), rect.height().toInt())
        if (bmp == null) { drawImagePlaceholder(canvas, rect, attrs); return }

        val radius = attrs.optString("radius").toFloatOrNull() ?: 8f
        canvas.save()
        val clip = android.graphics.Path().apply { addRoundRect(rect, radius, radius, android.graphics.Path.Direction.CW) }
        canvas.clipPath(clip)

        val bw = bmp.width.toFloat()
        val bh = bmp.height.toFloat()
        val scale = if (attrs.optString("fit") == "contain") min(rect.width() / bw, rect.height() / bh)
        else max(rect.width() / bw, rect.height() / bh)
        val dw = bw * scale
        val dh = bh * scale
        val dstLeft = rect.left + (rect.width() - dw) / 2f
        val dstTop = rect.top + (rect.height() - dh) / 2f
        canvas.drawBitmap(bmp, null, RectF(dstLeft, dstTop, dstLeft + dw, dstTop + dh), bitmapPaint)
        canvas.restore()
    }

    private fun drawImagePlaceholder(canvas: Canvas, rect: RectF, attrs: JSONObject) {
        if (rect.width() <= 0f || rect.height() <= 0f) return
        fillPaint.shader = null
        fillPaint.clearShadowLayer()
        fillPaint.color = defaultImage
        val radius = 8f
        canvas.drawRoundRect(rect, radius, radius, fillPaint)

        // simple "picture" glyph (mountain + dot) so an <Image> reads as an image, not a blank card
        strokePaint.color = Color.argb(160, 255, 255, 255)
        val pad = min(rect.width(), rect.height()) * 0.22f
        val glyph = RectF(rect.left + pad, rect.top + pad, rect.right - pad, rect.bottom - pad)
        if (glyph.width() > 2f && glyph.height() > 2f) {
            canvas.drawCircle(glyph.left + glyph.width() * 0.22f, glyph.top + glyph.height() * 0.28f, glyph.width() * 0.09f, strokePaint)
            val path = android.graphics.Path()
            path.moveTo(glyph.left, glyph.bottom)
            path.lineTo(glyph.left + glyph.width() * 0.38f, glyph.top + glyph.height() * 0.4f)
            path.lineTo(glyph.left + glyph.width() * 0.62f, glyph.bottom - glyph.height() * 0.2f)
            path.lineTo(glyph.left + glyph.width() * 0.8f, glyph.top + glyph.height() * 0.55f)
            path.lineTo(glyph.right, glyph.bottom)
            canvas.drawPath(path, strokePaint)
        }

        val rawSrc = attrs.optString("src")
        val label = when {
            rawSrc.isBlank() -> null
            rawSrc.startsWith("data:", ignoreCase = true) -> rawSrc.substringBefore(',').take(40) + "…"
            rawSrc.length > 80 -> rawSrc.take(77) + "…"
            else -> rawSrc
        }
        if (label != null) drawText(canvas, RectF(rect.left, rect.bottom - 16f, rect.right, rect.bottom), attrs, label, Color.argb(210, 255, 255, 255), singleLine = true)
    }

    private fun drawGrid(canvas: Canvas) {
        val step = 8f // 8dp baseline grid, standard mobile design unit
        var gx = 0f
        while (gx <= rootWidthPx) { canvas.drawLine(gx, 0f, gx, rootHeightPx.toFloat(), gridPaint); gx += step }
        var gy = 0f
        while (gy <= rootHeightPx) { canvas.drawLine(0f, gy, rootWidthPx.toFloat(), gy, gridPaint); gy += step }
    }

    private fun drawSafeArea(canvas: Canvas) {
        val margin = 16f
        canvas.drawRect(margin, margin, rootWidthPx - margin, rootHeightPx - margin, safeAreaPaint)
    }

    private fun layerDepth(node: JSONObject): Int {
        val kids = node.optJSONArray("children") ?: return 1
        var d = 0
        for (i in 0 until kids.length()) kids.optJSONObject(i)?.let { d = max(d, layerDepth(it)) }
        return d + 1
    }

    private fun drawLayers(canvas: Canvas, node: JSONObject, depth: Int) {
        val w = node.optDouble("w", 0.0).toFloat(); val h = node.optDouble("h", 0.0).toFloat()
        val kids = node.optJSONArray("children")
        if (w > 0f && h > 0f && w < 900_000_000f && h < 900_000_000f) {
            val x = node.optDouble("x", 0.0).toFloat(); val y = node.optDouble("y", 0.0).toFloat()
            val c = layerColors[depth % layerColors.size]
            val leaf = kids == null || kids.length() == 0
            layerFill.color = (c and 0x00FFFFFF) or ((if (leaf) 90 else 38) shl 24)
            layerStroke.color = (c and 0x00FFFFFF) or (220 shl 24)
            canvas.drawRect(x, y, x + w, y + h, layerFill)
            canvas.drawRect(x, y, x + w, y + h, layerStroke)
            if (w >= 34f && h >= 11f) {
                val name = node.optString("name").takeIf { it.isNotBlank() && !it.startsWith("column_") }?.let { "#$it" } ?: ""
                val label = node.optString("sourceTag").ifBlank { node.optString("kind") } + name
                layerText.color = c
                canvas.save(); canvas.clipRect(x, y, x + w, y + h)
                canvas.drawText(label, x + 3f, y + 9f, layerText)
                if (h >= 22f && w >= 60f) { layerText.color = Color.argb(160, 255, 255, 255); canvas.drawText("${w.toInt()}×${h.toInt()}", x + 3f, y + 18.5f, layerText) }
                canvas.restore()
            }
        }
        if (kids != null) for (i in 0 until kids.length()) kids.optJSONObject(i)?.let { drawLayers(canvas, it, depth + 1) }
    }

    /** مفتاح الألوان: مربع لكل مستوى (L0 = الجذر) أعلى يمين الشاشة. */
    private fun drawLayerLegend(canvas: Canvas, root: JSONObject) {
        val n = min(layerDepth(root), layerColors.size)
        val box = 9f; val gap = 3f
        var x = rootWidthPx - 6f - n * (box + gap)
        for (i in 0 until n) {
            layerFill.color = layerColors[i]; canvas.drawRect(x, 4f, x + box, 4f + box, layerFill)
            layerText.color = Color.WHITE; canvas.drawText("$i", x + 2.2f, 4f + box + 8f, layerText)
            x += box + gap
        }
    }

    private fun drawAllBounds(canvas: Canvas, node: JSONObject) {
        val w = node.optDouble("w", 0.0).toFloat(); val h = node.optDouble("h", 0.0).toFloat()
        if (w > 0f && h > 0f && w < 900_000_000f && h < 900_000_000f) {
            val x = node.optDouble("x", 0.0).toFloat(); val y = node.optDouble("y", 0.0).toFloat()
            canvas.drawRect(x, y, x + w, y + h, boundsPaint)
        }
        val kids = node.optJSONArray("children") ?: return
        for (i in 0 until kids.length()) kids.optJSONObject(i)?.let { drawAllBounds(canvas, it) }
    }

    private fun drawInspectHighlight(canvas: Canvas, node: JSONObject) {
        val x = node.optDouble("x", 0.0).toFloat()
        val y = node.optDouble("y", 0.0).toFloat()
        val w = node.optDouble("w", 0.0).toFloat()
        val h = node.optDouble("h", 0.0).toFloat()
        if (w <= 0f || h <= 0f) return
        canvas.drawRect(x, y, x + w, y + h, inspectHighlightPaint)
    }

    // ---- hit test (client-side; independent of the native tap-dispatch used for onTap handlers) ----

    private fun hitTest(node: JSONObject, x: Float, y: Float): JSONObject? {
        val nx = node.optDouble("x", 0.0).toFloat()
        val ny = node.optDouble("y", 0.0).toFloat()
        val nw = node.optDouble("w", 0.0).toFloat()
        val nh = node.optDouble("h", 0.0).toFloat()
        if (x < nx || y < ny || x > nx + nw || y > ny + nh) return null

        val children = node.optJSONArray("children")
        if (children != null) {
            for (i in children.length() - 1 downTo 0) {
                val child = children.optJSONObject(i) ?: continue
                val hit = hitTest(child, x, y)
                if (hit != null) return hit
            }
        }
        return node
    }

    // Mirrors rin_color.h's literal syntax (see that header's doc comment) so the preview
    // understands exactly what the native engine does: #rgb/#rgba/#rrggbb/#rrggbbaa (note:
    // RRGGBBAA order, NOT Android's own AARRGGBB — converted below), rgb()/rgba(),
    // hsl()/hsla(), and falls back to Android's own Color.parseColor() for named colors
    // (Android's built-in table overlaps the common CSS names this preview is likely to see).
    private fun parseHexColor(raw: String?, fallback: Int): Int {
        val s = raw?.trim()
        if (s.isNullOrBlank()) return fallback
        try {
            if (s[0] == '#') {
                val hex = s.substring(1)
                return when (hex.length) {
                    3 -> { // #rgb
                        val r = hex[0].toString().repeat(2).toInt(16)
                        val g = hex[1].toString().repeat(2).toInt(16)
                        val b = hex[2].toString().repeat(2).toInt(16)
                        Color.rgb(r, g, b)
                    }
                    4 -> { // #rgba
                        val r = hex[0].toString().repeat(2).toInt(16)
                        val g = hex[1].toString().repeat(2).toInt(16)
                        val b = hex[2].toString().repeat(2).toInt(16)
                        val a = hex[3].toString().repeat(2).toInt(16)
                        Color.argb(a, r, g, b)
                    }
                    6 -> Color.parseColor(s) // #rrggbb — Android already parses this directly
                    8 -> { // #rrggbbaa (this engine's order) -> Android wants #aarrggbb
                        val r = hex.substring(0, 2).toInt(16)
                        val g = hex.substring(2, 4).toInt(16)
                        val b = hex.substring(4, 6).toInt(16)
                        val a = hex.substring(6, 8).toInt(16)
                        Color.argb(a, r, g, b)
                    }
                    else -> fallback
                }
            }
            val low = s.lowercase()
            if (low.startsWith("rgb(") || low.startsWith("rgba(")) {
                val inner = s.substring(s.indexOf('(') + 1, s.lastIndexOf(')'))
                val parts = inner.split(',', '/').map { it.trim() }.filter { it.isNotEmpty() }
                if (parts.size < 3) return fallback
                fun chan(t: String): Int = if (t.endsWith('%')) (t.dropLast(1).toFloat() / 100f * 255f).toInt().coerceIn(0, 255)
                                            else t.toFloat().toInt().coerceIn(0, 255)
                val r = chan(parts[0]); val g = chan(parts[1]); val b = chan(parts[2])
                val a = if (parts.size >= 4) (parts[3].removeSuffix("%").toFloat().let { if (parts[3].endsWith('%')) it / 100f else it } * 255f).toInt().coerceIn(0, 255) else 255
                return Color.argb(a, r, g, b)
            }
            if (low.startsWith("hsl(") || low.startsWith("hsla(")) {
                val inner = s.substring(s.indexOf('(') + 1, s.lastIndexOf(')'))
                val parts = inner.split(',', '/').map { it.trim() }.filter { it.isNotEmpty() }
                if (parts.size < 3) return fallback
                val h = parts[0].toFloat()
                val sat = parts[1].removeSuffix("%").toFloat() / 100f
                val light = parts[2].removeSuffix("%").toFloat() / 100f
                val a = if (parts.size >= 4) parts[3].removeSuffix("%").toFloat().let { if (parts[3].endsWith('%')) it / 100f else it } else 1f
                val rgb = android.graphics.Color.HSVToColor(hslToHsv(h, sat, light))
                return Color.argb((a * 255f).toInt().coerceIn(0, 255), Color.red(rgb), Color.green(rgb), Color.blue(rgb))
            }
            if (low == "transparent") return Color.TRANSPARENT
            return Color.parseColor(s)
        } catch (t: Throwable) {
            return fallback
        }
    }

    // HSL (h: 0-360, s/l: 0-1) -> HSV float[3], since Android only ships an HSV helper.
    private fun hslToHsv(h: Float, s: Float, l: Float): FloatArray {
        val v = l + s * min(l, 1f - l)
        val sHsv = if (v <= 0f) 0f else 2f * (1f - l / v)
        return floatArrayOf(((h % 360f) + 360f) % 360f, sHsv.coerceIn(0f, 1f), v.coerceIn(0f, 1f))
    }

    /**
     * Reads the native engine's already-resolved paint color for [node] — the
     * `"resolvedColor"` field `indsin::fabricToJson` now emits from `indsin::resolveColor()` (see
     * rin_indsin_paint.h), i.e. `tone=`, a semantic `color="primary"`-style role name, and the
     * active `@theme=` already baked in exactly as the real Dye rasterizer would paint it.
     *
     * [parseHexColor] above can only ever understand a literal `color="#RRGGBB"` written
     * straight into the .rin source, so before this every one of those three cases was
     * completely invisible to this view and it silently fell back to its own hardcoded
     * per-kind palette instead — the preview not matching the code's actual colors. Null only
     * for a cached/old session JSON that predates this field, in which case callers fall back
     * to that same hardcoded default as before.
     */
    private fun resolvedColor(node: JSONObject): Int? {
        val hex = node.optString("resolvedColor")
        if (hex.length != 7 || hex[0] != '#') return null
        val base = try { Color.parseColor(hex) } catch (t: Throwable) { return null }
        val alpha = node.optDouble("resolvedAlpha", 1.0).toFloat().coerceIn(0f, 1f)
        if (alpha >= 0.999f) return base
        return Color.argb((alpha * 255f).toInt().coerceIn(0, 255), Color.red(base), Color.green(base), Color.blue(base))
    }

    /**
     * Same idea as [resolvedColor] but for a Strand's border/stroke — the
     * `"resolvedBorderColor"` field (an explicit `borderColor=` literal-or-role, else the active
     * Theme's `border` slot; see `indsin::resolveBorderColor()`). [drawBox] passes this as the
     * fallback for its own raw `borderColor=` read, so a `tone=`-free `border=` still gets a
     * sensible, theme-correct stroke color instead of drawBox's previous hardcoded
     * `Color.WHITE` fallback.
     */
    private fun resolvedBorderColor(node: JSONObject): Int? {
        val hex = node.optString("resolvedBorderColor")
        if (hex.length != 7 || hex[0] != '#') return null
        return try { Color.parseColor(hex) } catch (t: Throwable) { null }
    }
}
