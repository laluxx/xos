# systemd ExecStopPost, restricted to the disposable lab services.
if [ "${SERVICE_RESULT:-unknown}" != success ]; then
    printf 'XOS lab service failed: %s (%s/%s)\n' "${SERVICE_RESULT:-unknown}" "${EXIT_CODE:-unknown}" "${EXIT_STATUS:-unknown}" >&2
    printf 'XOS_LAB_FAILED_V1\n' > /dev/ttyS0
fi
