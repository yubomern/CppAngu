import { Component } from '@angular/core';

@Component({
  selector: 'app-appavatar',
  imports: [],
  templateUrl: './appavatar.html',
  styleUrl: './appavatar.scss'
})
export class Appavatar {
  constructor() {}
  id : string = 'appavatar';
  username  : string = 'ayoub';

  ngOnInit() {
    console.log('appavatar component initialized');
  }
  

}
