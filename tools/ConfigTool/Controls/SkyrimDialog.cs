using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using ChaosConfig.Core;

namespace ChaosConfig.Controls
{
	/// <summary>
	/// A question in the style of Skyrim's message boxes: a dark box with thin lines and an ornament,
	/// the text in the middle, the answers below. Replaces the Windows MessageBox.
	/// </summary>
	public sealed class SkyrimDialog : Window
	{
		MessageBoxResult _result;

		SkyrimDialog(Window a_owner, string a_message, MessageBoxButton a_buttons)
		{
			Owner = a_owner;
			Title = Loc.T("Window.Title");
			WindowStyle = WindowStyle.None;
			AllowsTransparency = true;
			Background = Brushes.Transparent;
			ResizeMode = ResizeMode.NoResize;
			ShowInTaskbar = false;
			SizeToContent = SizeToContent.WidthAndHeight;
			WindowStartupLocation = WindowStartupLocation.CenterOwner;
			UseLayoutRounding = true;
			FontFamily = (FontFamily)Application.Current.FindResource("UiFont");
			Foreground = (Brush)Application.Current.FindResource("Text");
			TextOptions.SetTextFormattingMode(this, TextFormattingMode.Display);
			AutomationProperties.SetName(this, a_message);

			var message = new TextBlock {
				Text = a_message,
				FontSize = 17,
				TextWrapping = TextWrapping.Wrap,
				TextAlignment = TextAlignment.Center,
				MaxWidth = 440,
				Margin = new Thickness(0, 20, 0, 22),
				HorizontalAlignment = HorizontalAlignment.Center,
			};

			var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 22, 0, 0) };
			void Add(string a_key, MessageBoxResult a_result, bool a_default, bool a_cancel)
			{
				var button = new Button {
					Content = Loc.T(a_key),
					MinWidth = 110,
					Margin = new Thickness(6, 0, 6, 0),
					IsDefault = a_default,
					IsCancel = a_cancel,
				};
				button.Click += (_, _) => {
					_result = a_result;
					if (!a_cancel) {  // a cancel button closes the dialog by itself (IsCancel)
						DialogResult = a_result == MessageBoxResult.Yes || a_result == MessageBoxResult.OK;
					}
				};
				buttons.Children.Add(button);
			}

			switch (a_buttons) {
			case MessageBoxButton.YesNoCancel:
				Add("Dialog.Yes", MessageBoxResult.Yes, true, false);
				Add("Dialog.No", MessageBoxResult.No, false, false);
				Add("Dialog.Cancel", MessageBoxResult.Cancel, false, true);
				break;
			case MessageBoxButton.YesNo:
				Add("Dialog.Yes", MessageBoxResult.Yes, true, false);
				Add("Dialog.No", MessageBoxResult.No, false, true);
				break;
			case MessageBoxButton.OKCancel:
				Add("Dialog.Ok", MessageBoxResult.OK, true, false);
				Add("Dialog.Cancel", MessageBoxResult.Cancel, false, true);
				break;
			default:
				Add("Dialog.Ok", MessageBoxResult.OK, true, true);
				break;
			}
			_result = a_buttons == MessageBoxButton.OK ? MessageBoxResult.OK : a_buttons == MessageBoxButton.YesNo ? MessageBoxResult.No : MessageBoxResult.Cancel;

			var ornament = (Style)Application.Current.FindResource("Ornament");
			var content = new StackPanel { Margin = new Thickness(44, 26, 44, 28) };
			content.Children.Add(new Control { Style = ornament, Width = 380 });
			content.Children.Add(message);
			content.Children.Add(new Control { Style = ornament, Width = 380 });
			content.Children.Add(buttons);

			Content = new Border {
				Background = (Brush)Application.Current.FindResource("DialogBg"),
				BorderBrush = (Brush)Application.Current.FindResource("FrameLine"),
				BorderThickness = new Thickness(1),
				Child = content,
				Effect = new System.Windows.Media.Effects.DropShadowEffect { BlurRadius = 30, ShadowDepth = 0, Opacity = 0.8, Color = Colors.Black },
				Margin = new Thickness(24),
			};

			MouseLeftButtonDown += (_, e) => {
				if (e.ButtonState == MouseButtonState.Pressed) {
					DragMove();
				}
			};
		}

		/// <summary>Shows the question over the (dimmed) owner window and returns the answer.</summary>
		public static MessageBoxResult Ask(Window a_owner, string a_message, MessageBoxButton a_buttons)
		{
			var dialog = new SkyrimDialog(a_owner, a_message, a_buttons);
			dialog.ShowDialog();
			return dialog._result;
		}
	}
}
