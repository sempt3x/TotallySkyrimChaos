using System;
using System.Globalization;
using System.Windows;
using System.Windows.Automation.Peers;
using System.Windows.Documents;
using System.Windows.Media;

namespace ChaosConfig.Controls
{
	/// <summary>
	/// Letter-spaced capitals, the way Skyrim's menus write headings and menu entries.
	/// WPF's TextBlock has no letter spacing, so this draws the text glyph by glyph.
	/// Screen readers get the text as written (not upper-cased, no spacing).
	/// </summary>
	public class Tracked : FrameworkElement
	{
		public static readonly DependencyProperty TextProperty = DependencyProperty.Register(nameof(Text), typeof(string), typeof(Tracked),
			new FrameworkPropertyMetadata("", FrameworkPropertyMetadataOptions.AffectsMeasure | FrameworkPropertyMetadataOptions.AffectsRender));

		public static readonly DependencyProperty SpacingProperty = DependencyProperty.Register(nameof(Spacing), typeof(double), typeof(Tracked),
			new FrameworkPropertyMetadata(2.0, FrameworkPropertyMetadataOptions.AffectsMeasure | FrameworkPropertyMetadataOptions.AffectsRender));

		public static readonly DependencyProperty UpperProperty = DependencyProperty.Register(nameof(Upper), typeof(bool), typeof(Tracked),
			new FrameworkPropertyMetadata(true, FrameworkPropertyMetadataOptions.AffectsMeasure | FrameworkPropertyMetadataOptions.AffectsRender));

		public static readonly DependencyProperty FontFamilyProperty = TextElement.FontFamilyProperty.AddOwner(typeof(Tracked),
			new FrameworkPropertyMetadata(SystemFonts.MessageFontFamily, FrameworkPropertyMetadataOptions.Inherits | FrameworkPropertyMetadataOptions.AffectsMeasure | FrameworkPropertyMetadataOptions.AffectsRender));

		public static readonly DependencyProperty FontSizeProperty = TextElement.FontSizeProperty.AddOwner(typeof(Tracked),
			new FrameworkPropertyMetadata(SystemFonts.MessageFontSize, FrameworkPropertyMetadataOptions.Inherits | FrameworkPropertyMetadataOptions.AffectsMeasure | FrameworkPropertyMetadataOptions.AffectsRender));

		public static readonly DependencyProperty FontWeightProperty = TextElement.FontWeightProperty.AddOwner(typeof(Tracked),
			new FrameworkPropertyMetadata(FontWeights.Normal, FrameworkPropertyMetadataOptions.Inherits | FrameworkPropertyMetadataOptions.AffectsMeasure | FrameworkPropertyMetadataOptions.AffectsRender));

		public static readonly DependencyProperty ForegroundProperty = TextElement.ForegroundProperty.AddOwner(typeof(Tracked),
			new FrameworkPropertyMetadata(Brushes.White, FrameworkPropertyMetadataOptions.Inherits | FrameworkPropertyMetadataOptions.AffectsRender));

		public string Text { get => (string)GetValue(TextProperty); set => SetValue(TextProperty, value); }
		public double Spacing { get => (double)GetValue(SpacingProperty); set => SetValue(SpacingProperty, value); }
		public bool Upper { get => (bool)GetValue(UpperProperty); set => SetValue(UpperProperty, value); }
		public FontFamily FontFamily { get => (FontFamily)GetValue(FontFamilyProperty); set => SetValue(FontFamilyProperty, value); }
		public double FontSize { get => (double)GetValue(FontSizeProperty); set => SetValue(FontSizeProperty, value); }
		public FontWeight FontWeight { get => (FontWeight)GetValue(FontWeightProperty); set => SetValue(FontWeightProperty, value); }
		public Brush Foreground { get => (Brush)GetValue(ForegroundProperty); set => SetValue(ForegroundProperty, value); }

		string Shown => Upper ? (Text ?? "").ToUpper(CultureInfo.CurrentCulture) : Text ?? "";

		FormattedText Glyph(string a_text, Brush a_brush) =>
			new FormattedText(a_text, CultureInfo.CurrentCulture, FlowDirection.LeftToRight,
				new Typeface(FontFamily, FontStyles.Normal, FontWeight, FontStretches.Normal), FontSize, a_brush, null,
				TextFormattingMode.Display, VisualTreeHelper.GetDpi(this).PixelsPerDip);

		protected override Size MeasureOverride(Size a_available)
		{
			var text = Shown;
			var height = Glyph("Ag", Brushes.White).Height;
			double width = 0;
			foreach (var c in text) {
				width += Glyph(c.ToString(), Brushes.White).WidthIncludingTrailingWhitespace + Spacing;
			}
			return new Size(text.Length > 0 ? Math.Max(0, width - Spacing) : 0, height);
		}

		protected override void OnRender(DrawingContext a_context)
		{
			double x = 0;
			foreach (var c in Shown) {
				var glyph = Glyph(c.ToString(), Foreground);
				a_context.DrawText(glyph, new Point(x, 0));
				x += glyph.WidthIncludingTrailingWhitespace + Spacing;
			}
		}

		protected override AutomationPeer OnCreateAutomationPeer() => new TrackedAutomationPeer(this);

		sealed class TrackedAutomationPeer : FrameworkElementAutomationPeer
		{
			public TrackedAutomationPeer(Tracked a_owner) : base(a_owner) { }

			protected override string GetNameCore() => ((Tracked)Owner).Text ?? "";
			protected override AutomationControlType GetAutomationControlTypeCore() => AutomationControlType.Text;
			protected override string GetClassNameCore() => "TextBlock";
			protected override bool IsControlElementCore() => true;
		}
	}
}
