Plot - C API
============

Plot options
------------

  .. c:macro:: elem_plot_show_units
  .. c:macro:: elem_plot_auto_limits
  .. c:macro:: elem_plot_clip_region

Legend Locations
-----------------

  .. c:macro:: elem_plot_left
  .. c:macro:: elem_plot_right
  .. c:macro:: elem_plot_bottom
  .. c:macro:: elem_plot_top
  .. c:macro:: elem_plot_inside_top_left
  .. c:macro:: elem_plot_inside_top_right
  .. c:macro:: elem_plot_inside_bottom_left
  .. c:macro:: elem_plot_inside_bottom_right
  .. c:macro:: elem_plot_inside_top
  .. c:macro:: elem_plot_inside_bottom
  .. c:macro:: elem_plot_inside_left
  .. c:macro:: elem_plot_inside_right

.. c:type:: elem_plot

  A plot is an object that is used to group and display one or more graphical elements. The elements that belong to a plot will share the same coordinates space, we will refer to this latter as the model coordinates space.

  The plot works by displaying on the screen a region of the model coordinates space.
  When in :c:macro:`elem_plot_auto_limits` the size of the region will be automatically adjusted to accommodate all the objects contained in the plot. Otherwise the size of the region should be explicitly given using the Plot's method :c:func:`elem_plot_set_limits`.

  When shown on the screen the plot will show all the objects it contains using for each of them a combination of stroking and filling.
  The plot will also display the X and Y axis with units and labels if the option :c:macro:`elem_plot_show_units` is used.

  The elements that belongs to a plot are organized in incremental *layers* of visualization that contains one or more graphical elements.
  Layers and be added or removed from a plot in an incremental fashion.

  Examples of a plot that contains two Path objects, drawn with different colors.

  .. figure:: plot-function-example.png

  .. c:function:: elem_plot *elem_plot_new(unsigned int flags)

    Create a new empty plot with options given by ``flags``.

  .. c:function:: void elem_plot_free(elem_plot *plot)

    Free the plot.

  .. c:function:: void elem_plot_set_title(elem_plot *plot, const char *title)

    Set the plot's title.

  .. c:function:: void elem_plot_set_x_axis_title(elem_plot *plot, const char *title)

    Set the X axis title.

  .. c:function:: void elem_plot_set_y_axis_title(elem_plot *plot, const char *title)

    Set the Y axis title.

  .. c:function:: void elem_plot_set_clip_mode(elem_plot *plot, bool flag)

    Set the clip mode. If true all the pixel drawn for the graphics elements are clipped in the plotting area.

  .. c:function:: void elem_plot_set_limits(elem_plot *plot, float x0, float y0, float x1, float y1)

    Explicitly set the plotting limits, along the two axis. Attention if the plot is in auto limits the limits will be changed when adding new objects.
    Limits are always specified in data units. A request with nonpositive, nonfinite,
    or unordered limits on a logarithmic axis is ignored.

  .. c:function:: bool elem_plot_set_axis_logarithmic(elem_plot *plot, int axis, bool logarithmic)

    Enable base-10 log scaling for ``elem_x_axis`` or ``elem_y_axis``. Pass
    ``false`` to restore linear scaling, or enable both axes for a log-log plot.
    Returns ``false`` for an invalid axis or incompatible existing explicit limits.
    Lines connect the projected samples; invalid samples break lines and are
    excluded from automatic limits. Paths with invalid samples are not filled.
    For Bézier paths, group placement precedes
    projection of the anchors and controls, and the resulting curve is flattened
    at screen resolution. This differs from projecting a curve defined in data
    space. Invalid anchors or controls break the contour and suppress fill;
    valid strokes resume at the next valid endpoint. Automatic limits include
    valid anchors and controls of accepted segments in data units.

  .. c:function:: void elem_plot_set_label_angle(elem_plot *plot, int axis, float angle)

    Set the angle in radians for the labels of the X axis.

  .. c:function:: void elem_plot_enable_label_format(elem_plot *plot, int axis, const char *fmt)

    Set the format to be used to write the label for the given axis. Follow the same format of the printf function but accepts only specifiers for integer and floating point numbers.

  .. c:function:: void elem_plot_commit_pending_draw(elem_plot *plot_object)

    Mark all pending changes as done and they are added to the plot elements.
    **Should not be used** as plots includes now a mechanism to perform this operation automatically.

  .. c:function:: void elem_plot_add(elem_plot *plot, elem_object *obj, elem_color stroke_color, float stroke_width, elem_color fill_color, int flags)

    Add a graphical object to the plot by specifying the stroke color, line's width and fill color.

  .. c:function:: bool elem_plot_push_layer(elem_plot *plot)

    Create a new empty layer.

  .. c:function:: bool elem_plot_pop_layer(elem_plot *plot)

    Discard the current layer with all its content. The previous layer will become the current one. If the plot has only one layer the operation has no effect.

  .. c:function:: elem_legend *elem_legend_new(void)

     Create an empty grouped legend.

  .. c:function:: void elem_legend_add_group(elem_legend *legend, elem_group *entry)

     Add a complete group as one legend entry. The legend consumes ``entry``.

     A text label can be built with :c:func:`elem_text_new`, positioned with
     :c:func:`elem_text_set_position`, and inserted into the entry group like
     any other ``elem_object``.

  .. c:function:: void elem_legend_free(elem_legend *legend)

     Free a legend that has not been placed on a plot.

  .. c:function:: elem_object *elem_text_new(const char *text, double size, double hjustif, double vjustif)

     Create a text object for insertion into a group or plot.

  .. c:function:: void elem_text_set_position(elem_object *text, double x, double y)

     Set the text anchor in the containing group's coordinates.

  .. c:function:: void elem_text_set_angle(elem_object *text, double angle)

     Set the text angle in radians.

  .. c:function:: void elem_plot_set_legend(elem_plot *plot, elem_legend *legend, int legend_location)

     Place a grouped legend. The plot consumes the legend handle.

  .. c:function:: void elem_plot_clear_legend(elem_plot *plot, int legend_location)

     Remove the legend at the given location.

  .. c:function:: void elem_plot_show(elem_plot *plot, unsigned width, unsigned height, unsigned flags)

    Show the plot on the screen with the given width and height.
    The flags argument accepts :c:macro:`elem_window_resize` and
    :c:macro:`elem_window_navigation`.
    It works internally by creating and showing on the screen a window.
    The function :c:func:`elem_window_wait` can be used to wait until the window is closed.

  .. c:function:: void elem_plot_wait(elem_plot *plot)

    If the plot is shown on the screen, using the :c:func:`elem_plot_show`, it waits until the window is closed.

  .. c:function:: int elem_plot_write_svg(elem_plot *plot, const char *filename, double width, double height)

    Write the plot as a SVG file with the given filename, width and height.
    As in a window, titles and tick labels keep their logical font sizes. A
    smaller export may show fewer tick labels or shortened titles.

  .. c:function:: int elem_plot_write_png(elem_plot *plot, const char *filename, unsigned width, unsigned height, double pixel_ratio)

    Render the plot and save it as an RGB PNG image. Width and height are
    logical screen units; the output pixel dimensions are rounded after
    scaling by ``pixel_ratio``.

  .. c:function:: int elem_plot_write_jpeg(elem_plot *plot, const char *filename, unsigned width, unsigned height, double pixel_ratio, int quality)

    Save the plot as an RGB JPEG image. ``quality`` must be in the range
    1--100. ``pixel_ratio`` has the same meaning as for
    :c:func:`elem_plot_write_png`.

  .. c:function:: int elem_plot_write_bmp(elem_plot *plot, const char *filename, unsigned width, unsigned height, double pixel_ratio)

    Save the plot as an RGB BMP image. ``pixel_ratio`` has the same meaning as
    for :c:func:`elem_plot_write_png`.
