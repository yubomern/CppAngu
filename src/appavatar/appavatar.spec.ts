import { ComponentFixture, TestBed } from '@angular/core/testing';

import { Appavatar } from './appavatar';

describe('Appavatar', () => {
  let component: Appavatar;
  let fixture: ComponentFixture<Appavatar>;

  beforeEach(async () => {
    await TestBed.configureTestingModule({
      imports: [Appavatar]
    })
    .compileComponents();

    fixture = TestBed.createComponent(Appavatar);
    component = fixture.componentInstance;
    fixture.detectChanges();
  });

  it('should create', () => {
    expect(component).toBeTruthy();
  });
});
