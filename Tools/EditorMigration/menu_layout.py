"""Optional, run from the full Unreal 5.9 Editor after migrate.py. Never replace a layout."""
import unreal as u

folder = "/Game/Fut4Fun/Blueprints"
name = "WBP_FutMenuWidget"
lib = u.EditorAssetLibrary
if not lib.does_asset_exist(folder + "/" + name):
    editor = u.get_editor_subsystem(u.WidgetBlueprintEditorSubsystem)
    # Compile against UserWidget until the required BindWidgets exist.
    widget_bp = editor.create_widget_blueprint(folder, name, u.UserWidget)
    if not widget_bp:
        raise RuntimeError(name)
    roots = editor.get_widgets(widget_bp).widgets
    if roots:
        editor.remove_widget(widget_bp, roots[0].widget)

    def child(cls, identifier, parent=None):
        info = editor.create_and_add_widget(widget_bp, cls, identifier, parent, -1)
        obj = info.widget
        if not obj:
            raise RuntimeError(identifier)
        if obj.get_name() != identifier:
            editor.rename_widget(widget_bp, obj, identifier)
        editor.toggle_widget_as_variable(widget_bp, obj, True)
        return obj

    blur = child(u.BackgroundBlur, "Blur")
    blur.set_blur_strength(4.)
    blur.set_horizontal_alignment(u.HorizontalAlignment.H_ALIGN_CENTER)
    blur.set_vertical_alignment(u.VerticalAlignment.V_ALIGN_FILL)
    frame = child(u.SizeBox, "Frame", blur)
    frame.set_width_override(560.)
    panel = child(u.Border, "Panel", frame)
    panel.set_brush_color(u.LinearColor(.009, .018, .044, .94))
    panel.set_padding(u.Margin(36., 26., 36., 26.))
    scroll = child(u.ScrollBox, "ScrollArea", panel)
    body = child(u.VerticalBox, "MenuBody", scroll)
    if blur.get_name() != "Blur" or body.get_name() != "MenuBody":
        raise RuntimeError("Required BindWidget names missing")
    u.BlueprintEditorLibrary.reparent_blueprint(widget_bp, u.load_class(None, "/Script/fut4fun.FutMenuWidget"))
    u.BlueprintEditorLibrary.compile_blueprint(widget_bp)
    if not lib.save_loaded_asset(widget_bp, False):
        raise RuntimeError(name)
