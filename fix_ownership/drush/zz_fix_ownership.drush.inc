<?php
/**
 * @file Drush hooks for the fix_ownership extension.
 */

/**
 * Implements drush_HOOK_post_COMMAND().
 */
function drush_zz_fix_ownership_post_provision_verify() {
  // The static copies and their platform keep the owners and groups their own
  // tasks set: the fixer below knows the folders of a Drupal, Backdrop, Grav or
  // Textpattern platform or site, and refuses these as none of them.
  if (function_exists('provision_platform_is_static') && provision_platform_is_static(d())) {
    return TRUE;
  }
  if (d()->type === 'platform') {
    $success = drush_shell_exec("sudo --non-interactive /usr/local/bin/fix-drupal-platform-ownership.sh --root=%s --script-user=%s --web-group=%s", d()->root, d()->server->script_user, d()->server->web_group);
  }
  elseif (d()->type === 'site') {
    $success = drush_shell_exec("sudo --non-interactive /usr/local/bin/fix-drupal-site-ownership.sh --site-path=%s --script-user=%s --web-group=%s", d()->site_path, d()->server->script_user, d()->server->web_group);
  }
  else {
    return TRUE;
  }

  $result = drush_shell_exec_output();
  foreach ($result as $index => $line) {
    if (!$success) { // Log the entire error as a warning.
      $line_status = 'warning';
    }
    else { // Only log the last line as success.
      $line_status = $index + 1 == count($result) ? 'success' : 'notice';
    }
    drush_log($line, $line_status);
  }
}

/**
 * Implements drush_HOOK_post_COMMAND().
 *
 * A deploy (Migrate, Clone, Restore) writes the site's files as the backend
 * user, and the fixer walks a site's files only on the day's first Verify,
 * while its day marker is missing from them. The deploy removes the marker,
 * so the Verify that follows it walks the files again.
 */
function drush_zz_fix_ownership_post_provision_deploy() {
  if (d()->type === 'site') {
    _zz_fix_ownership_drop_day_marker(d()->site_path);
  }
}

/**
 * Removes the ownership fixer's day markers from the site's files.
 *
 * @param string $site_path
 *   The site directory; its files/ may be a link to the site's files store.
 */
function _zz_fix_ownership_drop_day_marker($site_path) {
  $markers = glob(rtrim($site_path, '/') . '/files/ownership-fixed-*.pid');
  if (!is_array($markers)) {
    return;
  }
  foreach ($markers as $marker) {
    if (is_link($marker) || !is_file($marker)) {
      continue;
    }
    if (@unlink($marker)) {
      drush_log(dt('Removed @name from the site files, so the next Verify sets their ownership.', array('@name' => basename($marker))), 'notice');
    }
    else {
      drush_log(dt('Could not remove @name from the site files; the next Verify may skip them.', array('@name' => basename($marker))), 'notice');
    }
  }
}

/**
 * Implements hook_provision_drupal_chgrp_directories_alter().
 */
function zz_fix_ownership_provision_drupal_chgrp_directories_alter(&$chgrp, $url) {
  // We only handle chgrp's for 'verify' tasks, atm.
  $cmd = drush_get_command();
  if ($cmd['command'] === 'provision-verify') {
    foreach ($chgrp as $path => $group) {
      // Disable Aegir core's chgrp, since we handle it now.
      $chgrp[$path] = FALSE;
    }
  }
}

