Plot
====

.. cpp:namespace:: elem

.. cpp:class:: Plot

  A plot is an object that is used to group and display one or more graphical elements. The elements that belong to a plot will share the same coordinates space, we will refer to this latter as the model coordinates space.

  The plot works by displaying on the screen a region of the model coordinates space.
  When in :cpp:enumerator:`Autolimits` the size of the region will be automatically adjusted to accommodate all the objects contained in the plot. Otherwise the size of the region should be explicitly given using the Plot's method :cpp:func:`Plot::SetLimits`.

  When shown on the screen the plot will show all the objects it contains using for each of them a combination of stroking and filling.
  The plot will also display the X and Y axis with units and labels if the option :cpp:enumerator:`ShowUnits` is used.

  Plot titles, axis titles, and tick labels have fixed logical font sizes in both
  windows and SVG exports. At smaller sizes the plot may omit overlapping tick
  labels or shorten titles to fit.

  The elements that belongs to a plot are organized in incremental *layers* of visualization that contains one or more graphical elements.
  Layers and be added or removed from a plot in an incremental fashion.

  Examples of a plot that contains two Path objects, drawn with different colors.

  .. figure:: plot-function-example.png

  **Plot options**

  .. cpp:enumerator:: ShowUnits
  .. cpp:enumerator:: AutoLimits
  .. cpp:enumerator:: ClipRegion

  **LegendLocation values**

  .. cpp:enumerator:: LegendLocation::Left
  .. cpp:enumerator:: LegendLocation::Right
  .. cpp:enumerator:: LegendLocation::Bottom
  .. cpp:enumerator:: LegendLocation::Top
  .. cpp:enumerator:: LegendLocation::InsideTopLeft
  .. cpp:enumerator:: LegendLocation::InsideTopRight
  .. cpp:enumerator:: LegendLocation::InsideBottomLeft
  .. cpp:enumerator:: LegendLocation::InsideBottomRight
  .. cpp:enumerator:: LegendLocation::InsideTop
  .. cpp:enumerator:: LegendLocation::InsideBottom
  .. cpp:enumerator:: LegendLocation::InsideLeft
  .. cpp:enumerator:: LegendLocation::InsideRight

  Legends contain independently built :cpp:class:`Group` entries. Each entry
  is measured in logical screen coordinates and is placed without scaling its
  text, markers, or strokes.

  .. cpp:class:: Legend

    .. cpp:function:: void Add(Group entry)

      Add one complete group as a legend entry. An lvalue is copied and a
      moved value transfers ownership.

  .. cpp:function:: Plot(unsigned flags = 0)

    Create a new empty plot with options given by ``flags``.

  .. cpp:function:: void SetTitle(const char *title)

    Set the plot's title.

  .. cpp:function:: void SetXAxisTitle(const char *axis_title)

    Set the X axis title.

  .. cpp:function:: void SetYAxisTitle(const char *axis_title)

    Set the Y axis title.

  .. cpp:function:: void SetClipMode(bool flag)

    Set the clip mode. If true all the pixel drawn for the graphics elements are clipped in the plotting area.

  .. cpp:function:: void SetLimits(float x1, float y1, float x2, float y2)

    Explicitly set the plotting limits, along the two axis.
    If the plot is in auto limits mode the limits will be changed when adding new objects.
    Limits are always specified in data units. A request with nonpositive, nonfinite,
    or unordered limits on a logarithmic axis is ignored.

  .. cpp:function:: bool SetAxisLogarithmic(Axis axis, bool logarithmic = true)

    Set ``xAxis`` or ``yAxis`` to a base-10 log scale. Pass ``false`` to restore
    linear scaling. Enable both axes for a log-log plot. Returns ``false`` if
    the axis is invalid or its existing explicit limits are incompatible with
    log scaling.

    Paths connect the projected samples with straight lines. Nonfinite samples
    and samples with nonpositive coordinates on a log axis break the line and
    do not contribute to automatic limits. A path with invalid samples is not
    filled. For Bézier paths, group placement is applied first, then the
    anchors and controls are projected and the resulting curve is flattened
    at screen resolution. This differs from projecting a curve defined in data
    space. A segment with an invalid anchor or control is skipped and breaks
    the contour; valid strokes resume at the next valid endpoint. A broken
    Bézier path is not filled. Automatic limits include valid anchors and the
    controls of accepted segments in data units. Axis labels and navigation
    coordinates remain in data units.

  .. cpp:function:: void SetAxisLabelsAngle(const Axis& axis, float angle)

    Set the angle in radians for the labels of the X axis.

  .. cpp:function:: void EnableLabelFormat(const Axis& axis, const char *fmt)

    Set the format to be used to write the label for the given axis. Follow the same format of the printf function but accepts only specifiers for integer and floating point numbers.

  .. cpp:function:: void CommitPendingDraw()

    Mark all pending changes as done and they are added to the plot elements.
    **Should not be used** as plots includes now a mechanism to perform this operation automatically.

  .. cpp:function:: void Add(Object object, Color stroke_color, float stroke_width, Color fill_color, unsigned flags = property::Fill | property::Stroke)

    Add a graphical object to the plot by specifying the stroke color, line's width and fill color.

  .. cpp:function:: void AddStroke(Object object, Color color, float line_width, unsigned flags = property::Stroke)

    Add a graphical object to the plot by specifying the stroke color, line's width but without fill. Equivalent to :cpp:func:`Plot::Add` with fill color set to ``color::None``.

  .. cpp:function:: bool PushLayer()

    Create a new empty layer.

  .. cpp:function:: bool PopLayer()

    Discard the current layer with all its content. The previous layer will become the current one. If the plot has only one layer the operation has no effect.

  .. cpp:function:: void SetLegend(Legend legend, LegendLocation location)

    Replace the legend at the given location. Outside legends reserve measured
    space; inside legends are positioned relative to the active plot area.

  .. cpp:function:: void ClearLegend(LegendLocation location)

    Remove the legend at the given location.

  .. cpp:function:: void Show(unsigned width, unsigned height, unsigned flags)

    Show the plot on the screen with the given width and height.
    The flags argument accepts :cpp:enumerator:`WindowResize` and
    :cpp:enumerator:`WindowNavigation`.
    It works internally by creating and showing on the screen a window.
    The function :cpp:func:`Plot::Wait` can be used to wait until the window is closed.

  .. cpp:function:: void Wait()

    If the plot is shown on the screen, using the :cpp:func:`Plot::Show`, it waits until the window is closed.

  .. cpp:function:: bool WriteSvg(const char *filename, double width, double height)

    Write the plot as a SVG file with the given filename, width and height.

  .. cpp:function:: bool WritePng(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0)

    Render the plot and save it as an RGB PNG image. The dimensions are logical
    screen units; the output pixel dimensions are rounded after scaling by
    ``pixel_ratio``.

  .. cpp:function:: bool WriteJpeg(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0, int quality = 90)

    Save the plot as an RGB JPEG image. ``quality`` must be in the range
    1--100; larger values produce larger files with less compression.
    ``pixel_ratio`` has the same meaning as in :cpp:func:`Plot::WritePng`.

  .. cpp:function:: bool WriteBmp(const char *filename, unsigned width, unsigned height, double pixel_ratio = 1.0)

    Save the plot as an RGB BMP image. ``pixel_ratio`` has the same meaning as
    in :cpp:func:`Plot::WritePng`.


Drawing Properties
------------------

The following are used when adding an element into a plot to specify if should be stroked, filled or possibly both.
In addition some properties affect the way the object will be drawn on the screen.
The values are meant to be combined using logical bit operators.

.. cpp:namespace-push:: property

.. cpp:enumerator:: Fill

  Draw each closed polygon with a filling color.

.. cpp:enumerator:: Stroke

  Draw the stroking of the path or contour.

.. cpp:enumerator:: Outline

  Only the outline of the path will be drawn, without anti-aliasing.

.. cpp:enumerator:: Crisp

.. cpp:namespace-pop::
