package com.libnas.irca.ui

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.animateOffsetAsState
import androidx.compose.animation.core.tween
import androidx.compose.animation.core.withInfiniteAnimationFrameNanos
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.layout.boundsInWindow
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.repeatOnLifecycle
import com.libnas.irca.R
import com.libnas.irca.model.*
import kotlinx.coroutines.isActive
import java.util.Locale
import kotlin.math.roundToInt

@Composable
fun InputRedirectionApp(viewModel: ClientViewModel, onAbout: () -> Unit) {
    val state by viewModel.uiState.collectAsStateWithLifecycle()
    IrcaTheme(state.theme) {
        Scaffold(
            containerColor = MaterialTheme.colorScheme.background,
            topBar = { AppHeader(state.theme, viewModel::setTheme, onAbout) },
            bottomBar = { BottomBar(state.screen, viewModel::navigate) },
            contentWindowInsets = WindowInsets.safeDrawing
        ) { padding ->
            Box(Modifier.fillMaxSize().padding(padding).imePadding()) {
                when (state.screen) {
                    Screen.STATUS -> StatusPage(state, viewModel.monitor, viewModel::saveIp, viewModel::refreshMonitor)
                    Screen.MAPPING -> MappingPage(state, viewModel)
                    Screen.STICKS -> StickPage(state, viewModel)
                }
                if (!state.ready) {
                    LinearProgressIndicator(Modifier.fillMaxWidth().align(Alignment.TopCenter))
                }
            }
        }
        state.conflict?.let { conflict ->
            AlertDialog(
                onDismissRequest = { viewModel.resolveConflict(false) },
                title = { Text(stringResource(R.string.conflict_title)) },
                text = {
                    Text(stringResource(
                        if (conflict.special) R.string.conflict_special_msg else R.string.conflict_msg,
                        conflict.physicalName, conflict.otherTargetName
                    ))
                },
                confirmButton = {
                    if (!conflict.special) TextButton(onClick = { viewModel.resolveConflict(true) }) {
                        Text(stringResource(R.string.conflict_continue))
                    }
                },
                dismissButton = {
                    TextButton(onClick = { viewModel.resolveConflict(false) }) {
                        Text(stringResource(R.string.conflict_cancel))
                    }
                }
            )
        }
    }
}

@Composable
private fun AppHeader(theme: ThemeMode, onTheme: (ThemeMode) -> Unit, onAbout: () -> Unit) {
    var themeMenu by remember { mutableStateOf(false) }
    Surface(color = MaterialTheme.colorScheme.background) {
        Row(
            Modifier.fillMaxWidth().statusBarsPadding().padding(start = 20.dp, end = 12.dp, top = 10.dp, bottom = 10.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Box(Modifier.size(38.dp).clip(RoundedCornerShape(12.dp)).background(MaterialTheme.colorScheme.primaryContainer), Alignment.Center) {
                LineIcon(IconKind.CONTROLLER, MaterialTheme.colorScheme.primary, Modifier.size(23.dp))
            }
            Column(Modifier.weight(1f).padding(start = 10.dp)) {
                Text("IRCA", style = MaterialTheme.typography.titleLarge, fontWeight = FontWeight.ExtraBold, letterSpacing = 1.sp)
                Text(stringResource(R.string.ui_brand_subtitle), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant, letterSpacing = 1.1.sp)
            }
            Box {
                val appearance = stringResource(R.string.ui_theme)
                IconButton(onClick = { themeMenu = true }, Modifier.testTag("theme_button")) {
                    LineIcon(IconKind.THEME, MaterialTheme.colorScheme.onSurfaceVariant,
                        Modifier.size(22.dp).semantics { contentDescription = appearance })
                }
                DropdownMenu(expanded = themeMenu, onDismissRequest = { themeMenu = false }) {
                    listOf(ThemeMode.SYSTEM to R.string.ui_system, ThemeMode.LIGHT to R.string.ui_light, ThemeMode.DARK to R.string.ui_dark).forEach { (mode, label) ->
                        DropdownMenuItem(
                            text = { Text(stringResource(label)) },
                            onClick = { themeMenu = false; onTheme(mode) },
                            modifier = Modifier.testTag("theme_${mode.name.lowercase(Locale.ROOT)}"),
                            trailingIcon = { if (mode == theme) Text("✓", color = MaterialTheme.colorScheme.primary) }
                        )
                    }
                }
            }
            IconButton(onClick = onAbout) {
                val description = stringResource(R.string.about_title)
                LineIcon(IconKind.INFO, MaterialTheme.colorScheme.onSurfaceVariant, Modifier.size(22.dp).semantics { contentDescription = description })
            }
        }
    }
}

@Composable
private fun BottomBar(screen: Screen, onNavigate: (Screen) -> Unit) {
    Surface(color = MaterialTheme.colorScheme.surface) {
        Column {
            HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.7f))
            NavigationBar(containerColor = MaterialTheme.colorScheme.surface, tonalElevation = 0.dp) {
                listOf(
                    Triple(Screen.STATUS, R.string.ui_status, IconKind.STATUS),
                    Triple(Screen.MAPPING, R.string.ui_mapping, IconKind.CONTROLLER),
                    Triple(Screen.STICKS, R.string.ui_sticks, IconKind.STICK)
                ).forEach { (destination, title, icon) ->
                    NavigationBarItem(
                        selected = screen == destination,
                        onClick = { onNavigate(destination) },
                        icon = { LineIcon(icon, if (screen == destination) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant, Modifier.size(23.dp)) },
                        label = { Text(stringResource(title), fontSize = 11.sp, maxLines = 2, overflow = TextOverflow.Ellipsis) },
                        modifier = Modifier.testTag("nav_${destination.name.lowercase(Locale.ROOT)}"),
                        colors = NavigationBarItemDefaults.colors(
                            indicatorColor = MaterialTheme.colorScheme.primaryContainer,
                            selectedTextColor = MaterialTheme.colorScheme.primary,
                            unselectedTextColor = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                    )
                }
            }
        }
    }
}

@Composable
private fun PageColumn(tag: String, title: Int, subtitle: Int, content: @Composable ColumnScope.() -> Unit) {
    Column(
        Modifier.fillMaxSize().testTag(tag).verticalScroll(rememberScrollState()).padding(horizontal = 20.dp).padding(top = 18.dp, bottom = 24.dp),
        verticalArrangement = Arrangement.spacedBy(18.dp)
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(stringResource(title), style = MaterialTheme.typography.headlineMedium, fontWeight = FontWeight.Bold, letterSpacing = (-0.6).sp)
            Text(stringResource(subtitle), style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        content()
    }
}

@Composable
private fun StatusPage(state: ClientUiState, monitor: kotlinx.coroutines.flow.StateFlow<MonitorState>, onSaveIp: (String) -> Unit, onRefreshMonitor: () -> Unit) {
    PageColumn("status_page", R.string.ui_status, R.string.ui_status_subtitle) {
        DestinationCard(state)
        IpCard(state, onSaveIp)
        MonitorCard(monitor, state.ready, onRefreshMonitor)
    }
}

@Composable
private fun DestinationCard(state: ClientUiState) {
    val primary = MaterialTheme.colorScheme.primary
    Surface(color = MaterialTheme.colorScheme.primaryContainer, shape = RoundedCornerShape(24.dp)) {
        Column(Modifier.fillMaxWidth().padding(20.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(7.dp)) {
                    Text(stringResource(R.string.ui_destination), color = primary, style = MaterialTheme.typography.labelSmall, fontWeight = FontWeight.Bold, letterSpacing = 1.5.sp)
                    Text(stringResource(if (state.ip.isBlank()) R.string.ui_setup else R.string.ui_ready), style = MaterialTheme.typography.titleLarge, color = MaterialTheme.colorScheme.onPrimaryContainer, fontWeight = FontWeight.Bold)
                }
                ConsoleDrawing(primary, Modifier.padding(start = 12.dp).size(56.dp, 66.dp))
            }
            Text(stringResource(if (state.ip.isBlank()) R.string.ui_setup_hint else R.string.ui_ready_hint), color = MaterialTheme.colorScheme.onPrimaryContainer, style = MaterialTheme.typography.bodyMedium)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                InfoPill(stringResource(R.string.ui_udp_rate))
                InfoPill(stringResource(R.string.ui_udp_port))
            }
        }
    }
}

@Composable
private fun InfoPill(text: String) {
    Surface(shape = RoundedCornerShape(8.dp), color = MaterialTheme.colorScheme.surface.copy(alpha = 0.55f)) {
        Text(text, Modifier.padding(horizontal = 9.dp, vertical = 6.dp), color = MaterialTheme.colorScheme.onPrimaryContainer, style = MaterialTheme.typography.labelMedium, fontWeight = FontWeight.SemiBold)
    }
}

@Composable
private fun IpCard(state: ClientUiState, onSave: (String) -> Unit) {
    var draft by rememberSaveable(state.ip) { mutableStateOf(state.ip) }
    val focus = LocalFocusManager.current
    SectionCard {
        Text(stringResource(R.string.ui_ip_title), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
        OutlinedTextField(
            value = draft, onValueChange = { draft = it },
            enabled = state.ready && !state.pending, singleLine = true,
            placeholder = { Text(stringResource(R.string.ui_ip_hint), fontFamily = LocalAppMonospaceFontFamily.current) },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal, imeAction = ImeAction.Done),
            keyboardActions = KeyboardActions(onDone = { focus.clearFocus(); onSave(draft.trim()) }),
            isError = state.ipError,
            modifier = Modifier.fillMaxWidth().testTag("ip_address"),
            shape = RoundedCornerShape(12.dp),
            textStyle = MaterialTheme.typography.bodyLarge.copy(fontFamily = LocalAppMonospaceFontFamily.current),
            label = { Text("IPv4") }
        )
        if (state.ipError) Text(stringResource(R.string.ui_ip_error), color = MaterialTheme.colorScheme.error, style = MaterialTheme.typography.bodySmall)
        if (state.saveError) Text(stringResource(R.string.ui_save_error), color = MaterialTheme.colorScheme.error, style = MaterialTheme.typography.bodySmall)
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Text(
                if (!state.ready) stringResource(R.string.ui_initializing) else if (state.ipSaved) stringResource(R.string.ui_ip_saved) else stringResource(R.string.ui_udp_port),
                modifier = Modifier.weight(1f), style = MaterialTheme.typography.labelMedium,
                color = if (state.ipSaved) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant
            )
            Button(onClick = { focus.clearFocus(); onSave(draft.trim()) }, enabled = state.ready && !state.pending, shape = RoundedCornerShape(12.dp), modifier = Modifier.testTag("save_ip")) {
                Text(stringResource(R.string.bt_txt_save), Modifier.padding(horizontal = 8.dp))
            }
        }
    }
}

@Composable
private fun MonitorCard(monitorFlow: kotlinx.coroutines.flow.StateFlow<MonitorState>, ready: Boolean, onRefresh: () -> Unit) {
    val monitor by monitorFlow.collectAsStateWithLifecycle()
    val lifecycle = LocalLifecycleOwner.current.lifecycle
    var visible by remember { mutableStateOf(false) }
    val refresh by rememberUpdatedState(onRefresh)
    LaunchedEffect(lifecycle, ready, visible) {
        if (ready && visible) {
            lifecycle.repeatOnLifecycle(Lifecycle.State.RESUMED) {
                while (isActive) {
                    withInfiniteAnimationFrameNanos { refresh() }
                }
            }
        }
    }
    SectionCard(Modifier.onGloballyPositioned { coordinates ->
        val bounds = coordinates.boundsInWindow()
        visible = bounds.width > 0f && bounds.height > 0f
    }.testTag("input_monitor")) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
            Text(stringResource(R.string.title_input_monitor), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
            Text(stringResource(R.string.ui_live), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.primary, fontWeight = FontWeight.Bold, letterSpacing = 0.8.sp)
        }
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            StickGauge(stringResource(R.string.ui_circle_pad), monitor.leftX, monitor.leftY, Modifier.weight(1f))
            StickGauge(stringResource(R.string.ui_c_stick), monitor.rightX, monitor.rightY, Modifier.weight(1f))
        }
        HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant)
        MonitorRow(stringResource(R.string.ui_last_button), monitor.lastButton)
        MonitorRow(stringResource(R.string.ui_last_axis), monitor.lastAxis)
        MonitorRow(stringResource(R.string.ui_held), monitor.held)
        MonitorRow(stringResource(R.string.ui_sent), monitor.sent, accent = true)
        Text(stringResource(R.string.ui_local_output), color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.labelSmall)
    }
}

@Composable
private fun MonitorRow(label: String, value: String, accent: Boolean = false) {
    Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
        Text(label, style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
        Text(value.ifBlank { "—" }, fontFamily = LocalAppMonospaceFontFamily.current, style = MaterialTheme.typography.bodySmall, color = if (accent) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurface)
    }
}

@Composable
private fun StickGauge(label: String, x: Float, y: Float, modifier: Modifier = Modifier) {
    val line = MaterialTheme.colorScheme.outlineVariant
    val primary = MaterialTheme.colorScheme.primary
    val fill = MaterialTheme.colorScheme.surfaceVariant
    val position = animateOffsetAsState(
        targetValue = Offset(x.coerceIn(-1f, 1f), y.coerceIn(-1f, 1f)),
        animationSpec = tween(durationMillis = 16, easing = LinearEasing),
        label = "stick_position"
    )
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(7.dp)) {
        Canvas(Modifier.size(72.dp)) {
            val radius = size.minDimension / 2 - 3.dp.toPx()
            drawCircle(fill, radius)
            drawCircle(line, radius, style = Stroke(1.dp.toPx()))
            drawLine(line, Offset(center.x - radius, center.y), Offset(center.x + radius, center.y), 1.dp.toPx())
            drawLine(line, Offset(center.x, center.y - radius), Offset(center.x, center.y + radius), 1.dp.toPx())
            val dot = Offset(center.x + position.value.x * radius * .75f, center.y - position.value.y * radius * .75f)
            drawCircle(primary.copy(alpha = 0.18f), 11.dp.toPx(), dot)
            drawCircle(primary, 5.dp.toPx(), dot)
        }
        Text(label, style = MaterialTheme.typography.labelMedium, fontWeight = FontWeight.SemiBold)
        Text(String.format(Locale.ROOT, "X %+.2f  Y %+.2f", x, y), fontFamily = LocalAppMonospaceFontFamily.current, fontSize = 10.sp, color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

@Composable
private fun MappingPage(state: ClientUiState, vm: ClientViewModel) {
    var choosing by rememberSaveable { mutableStateOf<Int?>(null) }
    var reset by remember { mutableStateOf(false) }
    PageColumn("mapping_page", R.string.ui_mapping, R.string.ui_mapping_subtitle) {
        SectionCard {
            Text(stringResource(R.string.ui_swaps), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
            ToggleRow(R.string.ui_swap_ab, R.string.ui_swap_ab_hint, state.invertAB, state.ready,
                modifier = Modifier.testTag("quick_swap_ab")) { vm.setToggle(Setting.INVERT_AB, it) }
            CardDivider()
            ToggleRow(R.string.ui_swap_xy, R.string.ui_swap_xy_hint, state.invertXY, state.ready,
                modifier = Modifier.testTag("quick_swap_xy")) { vm.setToggle(Setting.INVERT_XY, it) }
        }
        state.captureTarget?.let { target ->
            Surface(color = MaterialTheme.colorScheme.primaryContainer, shape = RoundedCornerShape(16.dp)) {
                Column(Modifier.fillMaxWidth().padding(16.dp)) {
                    Text(stringResource(R.string.ui_capturing, targetName(target)), fontWeight = FontWeight.SemiBold, color = MaterialTheme.colorScheme.onPrimaryContainer)
                    TextButton(onClick = vm::cancelCapture) { Text(stringResource(R.string.capture_prompt_cancel)) }
                }
            }
        }
        Text(stringResource(R.string.ui_custom_hint), color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.bodyMedium)
        Text(stringResource(R.string.ui_mapping_source), color = MaterialTheme.colorScheme.onSurfaceVariant, style = MaterialTheme.typography.labelSmall, letterSpacing = 1.sp)
        InputRules.mappableTargetIndices.chunked(2).forEach { pair ->
            Row(Modifier.fillMaxWidth().height(IntrinsicSize.Min), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                pair.forEach { target ->
                    MappingTile(target, physicalLabel(state, state.mappings.getOrElse(target) { -1 }), state.captureTarget == target, state.ready, Modifier.weight(1f).fillMaxHeight()) { choosing = target }
                }
            }
        }
        OutlinedButton(onClick = { reset = true }, enabled = state.ready,
            modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp).testTag("reset_mapping"), shape = RoundedCornerShape(12.dp)) {
            Text(stringResource(R.string.reset_defaults))
        }
    }
    choosing?.let { target ->
        MappingDialog(target, state, onDismiss = { choosing = null }, onChoose = { physical -> choosing = null; vm.chooseMapping(target, physical) }, onCapture = { choosing = null; vm.captureMapping(target) })
    }
    if (reset) AlertDialog(
        onDismissRequest = { reset = false },
        title = { Text(stringResource(R.string.reset_defaults)) },
        text = { Text(stringResource(R.string.reset_defaults_confirm)) },
        confirmButton = { TextButton(onClick = { reset = false; vm.resetMappings() }) { Text(stringResource(android.R.string.ok)) } },
        dismissButton = { TextButton(onClick = { reset = false }) { Text(stringResource(android.R.string.cancel)) } }
    )
}

@Composable
private fun MappingTile(target: Int, physical: String, capturing: Boolean, enabled: Boolean, modifier: Modifier, onClick: () -> Unit) {
    Surface(
        modifier = modifier.clip(RoundedCornerShape(16.dp)).clickable(enabled = enabled, onClick = onClick).testTag("map_$target"),
        color = MaterialTheme.colorScheme.surface, shape = RoundedCornerShape(16.dp),
        border = BorderStroke(1.dp, if (capturing) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.outlineVariant)
    ) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text(targetName(target), style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary, fontWeight = FontWeight.Bold)
            Text(if (capturing) stringResource(R.string.capture_hint) else physical, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

@Composable
private fun MappingDialog(target: Int, state: ClientUiState, onDismiss: () -> Unit, onChoose: (Int) -> Unit, onCapture: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(stringResource(R.string.mapping_choose_title, targetName(target))) },
        text = {
            Column(Modifier.heightIn(max = 380.dp).verticalScroll(rememberScrollState())) {
                TextButton(onClick = onCapture, modifier = Modifier.fillMaxWidth()) { Text(stringResource(R.string.mapping_capture)) }
                HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant)
                InputRules.selectablePhysicalInputs.forEach { physical ->
                    Row(
                        Modifier.fillMaxWidth().selectable(state.mappings.getOrElse(target) { -1 } == physical, onClick = { onChoose(physical) }, role = Role.RadioButton).heightIn(min = 48.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        RadioButton(selected = state.mappings.getOrElse(target) { -1 } == physical, onClick = null)
                        Text(physicalLabel(state, physical), Modifier.padding(start = 12.dp), style = MaterialTheme.typography.bodyMedium)
                    }
                }
            }
        },
        confirmButton = { TextButton(onClick = onDismiss) { Text(stringResource(android.R.string.cancel)) } }
    )
}

@Composable
private fun physicalLabel(state: ClientUiState, index: Int): String = when (index) {
    -1 -> stringResource(R.string.mapping_none)
    6 -> "L / LB"
    7 -> "R / RB"
    8 -> "ZL / LT"
    9 -> "ZR / RT"
    12 -> stringResource(R.string.ui_mapping_up)
    13 -> stringResource(R.string.ui_mapping_down)
    14 -> stringResource(R.string.ui_mapping_left)
    15 -> stringResource(R.string.ui_mapping_right)
    16 -> stringResource(R.string.mapping_share_key)
    17 -> stringResource(R.string.mapping_capture_key)
    else -> state.physicalNames.getOrNull(index) ?: listOf("A", "B", "X", "Y", "SELECT", "START", "L", "R", "ZL", "ZR", "L3", "R3", "↑", "↓", "←", "→", "SHARE", "CAPTURE").getOrElse(index) { "—" }
}

private fun targetName(index: Int): String = listOf("A", "B", "X", "Y", "L", "R", "ZL", "ZR", "SELECT", "START", "POWER", "↑", "↓", "←", "→", "SHUTDOWN").getOrElse(index) { "—" }

@Composable
private fun StickPage(state: ClientUiState, vm: ClientViewModel) {
    PageColumn("sticks_page", R.string.ui_sticks, R.string.ui_sticks_subtitle) {
        SectionCard {
            ToggleRow(R.string.ui_swap_sticks, R.string.ui_swap_sticks_hint, state.swapJoysticks, state.ready,
                modifier = Modifier.testTag("swap_sticks")) { vm.setToggle(Setting.SWAP_STICKS, it) }
        }
        SectionCard {
            Text(stringResource(R.string.right_stick_conversion), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
            Text(stringResource(R.string.ui_stick_mode_hint), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            listOf(
                R.string.ui_normal_mode to R.string.ui_normal_hint,
                R.string.ui_dpad_mode to R.string.ui_dpad_hint,
                R.string.ui_abxy_mode to R.string.ui_abxy_hint,
                R.string.ui_smash_mode to R.string.ui_smash_hint
            ).forEachIndexed { index, (title, description) ->
                Row(
                    Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp))
                        .background(if (state.rightStickMode == index) MaterialTheme.colorScheme.primaryContainer.copy(alpha = 0.65f) else Color.Transparent)
                        .selectable(state.rightStickMode == index, enabled = state.ready, role = Role.RadioButton, onClick = { vm.setRightStickMode(index) })
                        .testTag("stick_mode_$index").padding(10.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    RadioButton(selected = state.rightStickMode == index, onClick = null, enabled = state.ready)
                    Column(Modifier.weight(1f).padding(start = 12.dp), verticalArrangement = Arrangement.spacedBy(3.dp)) {
                        Text(stringResource(title), style = MaterialTheme.typography.bodyLarge, fontWeight = FontWeight.SemiBold)
                        Text(stringResource(description), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
            }
        }
        SectionCard {
            Text(stringResource(R.string.ui_output_options), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
            ToggleRow(R.string.disable_c, if (state.rightStickMode == 0) R.string.ui_disable_c_hint else R.string.disable_c_forced, state.disableCStick, state.ready && state.rightStickMode == 0) { vm.setToggle(Setting.DISABLE_C, it) }
            CardDivider()
            ToggleRow(R.string.invert_y, R.string.ui_invert_left_hint, state.invertY, state.ready) { vm.setToggle(Setting.INVERT_Y, it) }
            CardDivider()
            ToggleRow(R.string.invert_cpp_y, R.string.ui_invert_right_hint, state.invertCppY, state.ready) { vm.setToggle(Setting.INVERT_CPP_Y, it) }
        }
        SectionCard {
            Text(stringResource(R.string.ui_analog_range), style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold)
            RangeControl(
                stringResource(if (state.swapJoysticks) R.string.ui_range_right_stick else R.string.ui_range_left_stick,
                    stringResource(R.string.ui_circle_pad)),
                state.stickRangePercent, state.ready, "circle_range", { vm.setRange(false, it) }, vm::saveRanges)
            CardDivider()
            RangeControl(
                stringResource(if (state.swapJoysticks) R.string.ui_range_left_stick else R.string.ui_range_right_stick,
                    stringResource(R.string.ui_c_stick)),
                state.cppRangePercent, state.ready, "cstick_range", { vm.setRange(true, it) }, vm::saveRanges)
            Text(stringResource(R.string.ui_range_hint), style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
            Text(stringResource(R.string.ui_range_footer), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
    }
}

@Composable
private fun RangeControl(title: String, value: Int, enabled: Boolean, tag: String, onValue: (Int) -> Unit, onFinish: () -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Text(title, modifier = Modifier.weight(1f), style = MaterialTheme.typography.bodyLarge, fontWeight = FontWeight.Medium)
            Text(String.format(Locale.ROOT, "%.1f%%", value / 10f), color = MaterialTheme.colorScheme.primary, fontFamily = LocalAppMonospaceFontFamily.current, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.SemiBold, maxLines = 1)
        }
        Slider(value = value.toFloat(), onValueChange = { onValue(it.roundToInt()) }, valueRange = 500f..1000f, steps = 499, onValueChangeFinished = onFinish, enabled = enabled, modifier = Modifier.fillMaxWidth().testTag(tag).semantics { contentDescription = title })
    }
}

@Composable
private fun ToggleRow(title: Int, description: Int, checked: Boolean, enabled: Boolean,
                      modifier: Modifier = Modifier, onChecked: (Boolean) -> Unit) {
    Row(
        modifier.fillMaxWidth().clip(RoundedCornerShape(8.dp)).toggleable(value = checked, enabled = enabled, role = Role.Switch, onValueChange = onChecked).padding(vertical = 7.dp),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(14.dp)
    ) {
        Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Text(stringResource(title), style = MaterialTheme.typography.bodyLarge, fontWeight = FontWeight.Medium)
            Text(stringResource(description), style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        Switch(checked = checked, onCheckedChange = null, enabled = enabled)
    }
}

@Composable
private fun SectionCard(modifier: Modifier = Modifier, content: @Composable ColumnScope.() -> Unit) {
    Surface(
        modifier = modifier.fillMaxWidth(), shape = RoundedCornerShape(20.dp), color = MaterialTheme.colorScheme.surface,
        border = BorderStroke(1.dp, MaterialTheme.colorScheme.outlineVariant.copy(alpha = 0.65f))
    ) {
        Column(Modifier.fillMaxWidth().padding(18.dp), verticalArrangement = Arrangement.spacedBy(14.dp), content = content)
    }
}

@Composable
private fun CardDivider() = HorizontalDivider(color = MaterialTheme.colorScheme.outlineVariant.copy(alpha = .7f))

private enum class IconKind { STATUS, CONTROLLER, STICK, THEME, INFO }

@Composable
private fun LineIcon(kind: IconKind, tint: Color, modifier: Modifier = Modifier) {
    Canvas(modifier) {
        val w = size.width; val h = size.height
        val stroke = 1.7.dp.toPx()
        fun line(x1: Float, y1: Float, x2: Float, y2: Float) = drawLine(tint, Offset(w * x1, h * y1), Offset(w * x2, h * y2), stroke, StrokeCap.Round)
        when (kind) {
            IconKind.STATUS -> {
                drawRoundRect(tint, Offset(w * .12f, h * .08f), Size(w * .76f, h * .51f), CornerRadius(stroke), style = Stroke(stroke))
                line(.03f, .76f, .97f, .76f); line(.28f, .93f, .72f, .93f)
                line(.4f, .59f, .4f, .75f); line(.6f, .59f, .6f, .75f)
            }
            IconKind.CONTROLLER -> {
                drawRoundRect(tint, Offset(w * .05f, h * .22f), Size(w * .9f, h * .6f), CornerRadius(w * .2f), style = Stroke(stroke))
                line(.21f, .51f, .41f, .51f); line(.31f, .41f, .31f, .61f)
                drawCircle(tint, stroke, Offset(w * .7f, h * .43f)); drawCircle(tint, stroke, Offset(w * .8f, h * .59f))
            }
            IconKind.STICK -> {
                drawCircle(tint, w * .34f, Offset(w * .5f, h * .44f), style = Stroke(stroke))
                drawCircle(tint, w * .1f, Offset(w * .5f, h * .44f))
                line(.16f, .91f, .84f, .91f); line(.5f, .79f, .5f, .9f)
            }
            IconKind.THEME -> {
                drawCircle(tint, w * .39f, style = Stroke(stroke))
                drawArc(tint, -90f, 180f, useCenter = true, topLeft = Offset(w * .11f, h * .11f), size = Size(w * .78f, h * .78f))
            }
            IconKind.INFO -> {
                drawCircle(tint, w * .4f, style = Stroke(stroke))
                drawCircle(tint, stroke * .65f, Offset(w * .5f, h * .32f))
                line(.5f, .48f, .5f, .72f)
            }
        }
    }
}

@Composable
private fun ConsoleDrawing(tint: Color, modifier: Modifier = Modifier) {
    Canvas(modifier) {
        val w = size.width; val h = size.height
        val stroke = 1.5.dp.toPx()
        drawRoundRect(tint, Offset(w * .12f, 0f), Size(w * .76f, h * .46f), CornerRadius(6.dp.toPx()), style = Stroke(stroke))
        drawRoundRect(tint.copy(alpha = .22f), Offset(w * .23f, h * .08f), Size(w * .54f, h * .29f), CornerRadius(2.dp.toPx()))
        drawRoundRect(tint, Offset(0f, h * .52f), Size(w, h * .46f), CornerRadius(6.dp.toPx()), style = Stroke(stroke))
        drawRoundRect(tint.copy(alpha = .22f), Offset(w * .25f, h * .59f), Size(w * .5f, h * .31f), CornerRadius(2.dp.toPx()))
        drawCircle(tint, 2.dp.toPx(), Offset(w * .12f, h * .69f))
        drawCircle(tint, 1.3.dp.toPx(), Offset(w * .85f, h * .69f))
        drawCircle(tint, 1.3.dp.toPx(), Offset(w * .9f, h * .75f))
    }
}

@Preview(showBackground = true, widthDp = 360, heightDp = 820)
@Composable
private fun StatusLightPreview() {
    IrcaTheme(ThemeMode.LIGHT) {
        Surface(color = MaterialTheme.colorScheme.background) {
            PageColumn("preview", R.string.ui_status, R.string.ui_status_subtitle) {
                DestinationCard(ClientUiState(ready = true, ip = "192.168.1.100"))
                IpCard(ClientUiState(ready = true, ip = "192.168.1.100"), {})
            }
        }
    }
}

@Preview(showBackground = true, widthDp = 360, heightDp = 820, uiMode = android.content.res.Configuration.UI_MODE_NIGHT_YES)
@Composable
private fun StatusDarkPreview() {
    IrcaTheme(ThemeMode.DARK) {
        Surface(color = MaterialTheme.colorScheme.background) {
            PageColumn("preview", R.string.ui_status, R.string.ui_status_subtitle) {
                DestinationCard(ClientUiState(ready = true, ip = "192.168.1.100"))
                IpCard(ClientUiState(ready = true, ip = "192.168.1.100"), {})
            }
        }
    }
}
