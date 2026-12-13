using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Data;

namespace ChaosConfig.Controls
{
	/// <summary>One setting: title and description on the left, the control on the right (template in Theme.xaml).</summary>
	public class SettingRow : ContentControl
	{
		public static readonly DependencyProperty TitleProperty =
			DependencyProperty.Register(nameof(Title), typeof(string), typeof(SettingRow));

		public static readonly DependencyProperty DescriptionProperty =
			DependencyProperty.Register(nameof(Description), typeof(string), typeof(SettingRow));

		static SettingRow()
		{
			DefaultStyleKeyProperty.OverrideMetadata(typeof(SettingRow), new FrameworkPropertyMetadata(typeof(SettingRow)));
		}

		public SettingRow()
		{
			Loaded += (_, _) => NameInputs(Content);
		}

		/// <summary>Screen readers: inputs without their own label get the row title as their name (in the current language).</summary>
		void NameInputs(object a_element)
		{
			if (a_element is TextBox || a_element is ToggleButton || a_element is Slider) {
				var control = (Control)a_element;
				if (string.IsNullOrEmpty(AutomationProperties.GetName(control)) && !(control is ContentControl { Content: string })) {
					control.SetBinding(AutomationProperties.NameProperty, new Binding(nameof(Title)) { Source = this });
				}
				return;
			}
			if (a_element is DependencyObject parent) {
				foreach (var child in LogicalTreeHelper.GetChildren(parent)) {
					NameInputs(child);
				}
			}
		}

		public string Title
		{
			get => (string)GetValue(TitleProperty);
			set => SetValue(TitleProperty, value);
		}

		public string Description
		{
			get => (string)GetValue(DescriptionProperty);
			set => SetValue(DescriptionProperty, value);
		}
	}
}
