using System.Collections.Generic;
using System.ComponentModel;
using System.Runtime.CompilerServices;

namespace ChaosConfig.Model
{
	public abstract class ObservableObject : INotifyPropertyChanged
	{
		readonly Dictionary<string, object> _values = new Dictionary<string, object>();

		public event PropertyChangedEventHandler PropertyChanged;

		protected T Get<T>(T a_default = default, [CallerMemberName] string a_name = null) =>
			_values.TryGetValue(a_name, out var value) ? (T)value : a_default;

		protected bool Set<T>(T a_value, [CallerMemberName] string a_name = null)
		{
			if (_values.TryGetValue(a_name, out var old) && Equals(old, a_value)) {
				return false;
			}
			_values[a_name] = a_value;
			Raise(a_name);
			OnValueChanged(a_name);
			return true;
		}

		protected void Raise(string a_name) => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(a_name));

		/// <summary>Every binding reads every property again, e.g. after the language changed.</summary>
		public void RaiseAll() => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(string.Empty));

		protected virtual void OnValueChanged(string a_name) { }
	}
}
