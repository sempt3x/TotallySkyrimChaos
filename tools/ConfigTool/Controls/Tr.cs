using System;
using System.Windows.Data;
using System.Windows.Markup;
using ChaosConfig.Core;

namespace ChaosConfig.Controls
{
	/// <summary>{c:Tr Key}: a text from Strings.cs that follows the language setting.</summary>
	[MarkupExtensionReturnType(typeof(object))]
	public sealed class Tr : MarkupExtension
	{
		public Tr() { }

		public Tr(string a_key) => Key = a_key;

		[ConstructorArgument("a_key")]
		public string Key { get; set; }

		public override object ProvideValue(IServiceProvider a_services) =>
			new Binding("[" + Key + "]") { Source = Loc.Instance, Mode = BindingMode.OneWay }.ProvideValue(a_services);
	}
}
