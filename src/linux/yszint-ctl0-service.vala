namespace Yszint {
	/**
	 * Persistent KPM ctl0 dispatch service (Patch E).
	 *
	 * Exposes the supercall-based ctl0 path (built by Patch C for shadow
	 * operations) as a generic Frida service. Client code opens it with
	 * `device.open_service("yszint-ctl0")` and calls
	 * `service.request({"type": "ctl0", "module": ..., "verb": ...})` to
	 * dispatch any KPM ctl0 verb WITHOUT spawning a process per call —
	 * collapsing the `adb shell + ndkctl + kpatch` fanout that caps
	 * sustained automation.
	 *
	 * Superkey: the supercall path requires gum_yszint_shadow_init() to have
	 * stored the KernelPatch superkey. yszint-server primes this at startup
	 * from the YSZINT_SUPERKEY environment variable (see
	 * server/server-glue.c, Patch E). No agent / Interceptor.enableShadow is
	 * required.
	 *
	 * Lifecycle: created on open_service and usable until cancel() is called
	 * or the parent transport drops. Per-call errors throw GLib.Error but do
	 * NOT close the session (matches LinuxSyscallTraceServiceSession).
	 *
	 * Statelessness: the supercall path is stateless per-call, so multiple
	 * clients each opening the service work without coordination.
	 */
	private sealed class LinuxCtl0ServiceSession : Object, ServiceSession {
		/* Output buffer capacity — matches Patch C's CTL0_OUT_SIZE. */
		private const int CTL0_OUT_SIZE = 256;

		/* Sanity caps — request fields beyond these are rejected to defend
		 * against accidental megabyte payloads. KPM verbs are short (sub-100
		 * chars in practice). */
		private const int MAX_MODULE_LEN = 64;
		private const int MAX_VERB_LEN = 1024;

		private bool closed = false;

		public async void activate (Cancellable? cancellable) throws Error, IOError {
			/* No state to spin up; the supercall path is per-request. */
			if (closed)
				throw new Error.INVALID_OPERATION ("Service is closed");
		}

		public async void cancel (Cancellable? cancellable) throws IOError {
			if (closed)
				return;
			closed = true;
			close ();
		}

		public async Variant request (Variant parameters, Cancellable? cancellable = null) throws Error, IOError {
			if (closed)
				throw new Error.INVALID_OPERATION ("Service is closed");

			var reader = new VariantReader (parameters);

			string type = reader.read_member ("type").get_string_value ();
			reader.end_member ();
			if (type != "ctl0")
				throw new Error.INVALID_ARGUMENT ("Unsupported request type: %s", type);

			if (!reader.has_member ("module"))
				throw new Error.INVALID_ARGUMENT ("Missing 'module' field");
			string module = reader.read_member ("module").get_string_value ();
			reader.end_member ();
			if (module.length == 0 || module.length > MAX_MODULE_LEN)
				throw new Error.INVALID_ARGUMENT ("Invalid module length");

			if (!reader.has_member ("verb"))
				throw new Error.INVALID_ARGUMENT ("Missing 'verb' field");
			string verb = reader.read_member ("verb").get_string_value ();
			reader.end_member ();
			if (verb.length == 0 || verb.length > MAX_VERB_LEN)
				throw new Error.INVALID_ARGUMENT ("Invalid verb length");

			/*
			 * gum_yszint_kpm_ctl0 issues the supercall directly using the
			 * superkey stored by gum_yszint_shadow_init(). If the superkey was
			 * never set (YSZINT_SUPERKEY absent at server startup), or the KPM
			 * is unreachable, the supercall returns a negative value — surfaced
			 * to the client as ok=false / ret<0, NOT thrown.
			 */
			char out_buf[CTL0_OUT_SIZE];
			Memory.set (out_buf, 0, CTL0_OUT_SIZE);

			long ret = gum_yszint_kpm_ctl0 (module, verb, out_buf, CTL0_OUT_SIZE);

			/* Defensive NUL-termination: bound the buffer before the (string)
			 * cast in case the KPM filled every byte without a terminator. */
			out_buf[CTL0_OUT_SIZE - 1] = '\0';
			string reply = (string) out_buf;

			var b = new VariantBuilder (VariantType.VARDICT);
			vardict_add (b, "ok", new Variant.boolean (ret >= 0));
			vardict_add (b, "ret", new Variant.int64 (ret));
			vardict_add (b, "reply", new Variant.string (reply));
			return b.end ();
		}

		private static void vardict_add (VariantBuilder b, string key, Variant val) {
			b.add_value (new Variant.dict_entry (new Variant.string (key), new Variant.variant (val)));
		}

		/* Provided by frida-gum (Patch E header change). Direct kp_supercall:
		 * parameterized module, raw long return. */
		[CCode (cname = "gum_yszint_kpm_ctl0")]
		private extern static long gum_yszint_kpm_ctl0 (string module, string command,
			[CCode (array_length = false)] char[] out_buf, long out_len);
	}
}
